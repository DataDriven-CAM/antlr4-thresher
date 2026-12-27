#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <cairns/fixed_stack.h>
#include "LexerGenerator.h"

namespace sylvanmats::primeval {

template <typename TokenKind>
struct LexerToken {
    TokenKind kind{};
    uint16_t rule_index{0};
    size_t start{0};
    size_t end{0};
    std::u8string_view text{};

    [[nodiscard]] constexpr bool is_eof() const noexcept {
        return kind == TokenKind{};
    }
};

template <typename TokenKind, typename RuleTable>
class LexerStream {
private:
    const RuleTable& rules_;
    std::u8string_view grammar_src_;
    std::u8string_view input_;
    bool include_hidden{false}; 
    size_t cursor_{0};
    cairns::fixed_stack<size_t, 16> mode_stack_{}; // Mode name hash/offset stack

    [[nodiscard]] static constexpr char32_t peek_codepoint(std::u8string_view sv, size_t pos, size_t& byte_len) noexcept {
        if (pos >= sv.size()) {
            byte_len = 0;
            return 0;
        }
        char8_t b0 = sv[pos];
        if (b0 < 0x80) {
            byte_len = 1;
            return static_cast<char32_t>(b0);
        }
        if ((b0 & 0xE0) == 0xC0 && pos + 1 < sv.size()) {
            byte_len = 2;
            return ((b0 & 0x1F) << 6) | (sv[pos + 1] & 0x3F);
        }
        if ((b0 & 0xF0) == 0xE0 && pos + 2 < sv.size()) {
            byte_len = 3;
            return ((b0 & 0x0F) << 12) | ((sv[pos + 1] & 0x3F) << 6) | (sv[pos + 2] & 0x3F);
        }
        if ((b0 & 0xF8) == 0xF0 && pos + 3 < sv.size()) {
            byte_len = 4;
            return ((b0 & 0x07) << 18) | ((sv[pos + 1] & 0x3F) << 12) |
                   ((sv[pos + 2] & 0x3F) << 6) | (sv[pos + 3] & 0x3F);
        }
        byte_len = 1;
        return static_cast<char32_t>(b0);
    }

    // Decodes an ANTLR4 literal slice (which may contain \uXXXX or \' escapes) and matches at pos
    [[nodiscard]] constexpr bool match_literal_atom(const LexerAtom& atom, size_t pos, size_t& out_pos) const noexcept {
        std::u8string_view lit = grammar_src_.substr(atom.start, atom.end - atom.start);
        size_t li = 0;
        size_t ip = pos;

        if (atom.negated) {
            size_t cp_bytes = 0;
            char32_t in_cp = peek_codepoint(input_, ip, cp_bytes);
            if (cp_bytes == 0) return false;
            char32_t lit_cp = decode_utf8_char(lit, li);
            if (in_cp == lit_cp) return false;
            out_pos = ip + cp_bytes;
            return true;
        }

        while (li < lit.size()) {
            char32_t expected = decode_utf8_char(lit, li);
            size_t cp_bytes = 0;
            char32_t actual = peek_codepoint(input_, ip, cp_bytes);
            if (cp_bytes == 0 || actual != expected) return false;
            ip += cp_bytes;
        }
        out_pos = ip;
        return true;
    }

    [[nodiscard]] constexpr bool match_char_class_atom(const LexerAtom& atom, size_t pos, size_t& out_pos) const noexcept {
        size_t cp_bytes = 0;
        char32_t cp = peek_codepoint(input_, pos, cp_bytes);
        if (cp_bytes == 0) return false;

        bool in_set = false;
        for (size_t i = 0; i < atom.char_ranges.size(); ++i) {
            if (cp >= atom.char_ranges[i].first && cp <= atom.char_ranges[i].last) {
                in_set = true;
                break;
            }
        }
        if (atom.negated) in_set = !in_set;
        if (!in_set) return false;

        out_pos = pos + cp_bytes;
        return true;
    }

    // Finds next '|' at target_depth before group_end, or returns group_end
    [[nodiscard]] static constexpr size_t find_next_alt(
        const auto& atoms,
        size_t idx,
        size_t group_end,
        uint16_t target_depth
    ) noexcept {
        for (size_t k = idx; k < group_end; ++k) {
            if (atoms[k].kind == LexerAtomKind::alt && atoms[k].paren_depth == target_depth) {
                return k;
            }
        }
        return group_end;
    }

    // Matches a single atom (without its quantifier) starting at pos
    [[nodiscard]] constexpr bool match_single_atom(
        const auto& atoms,
        size_t atom_idx,
        size_t pos,
        size_t& out_pos
    ) const noexcept {
        const auto& atom = atoms[atom_idx];
        switch (atom.kind) {
            case LexerAtomKind::literal:
                return match_literal_atom(atom, pos, out_pos);
            case LexerAtomKind::char_class:
                return match_char_class_atom(atom, pos, out_pos);
            case LexerAtomKind::identifier_ref:
                if (atom.ref_rule_index < rules_.size()) {
                    return match_rule_at(atom.ref_rule_index, pos, out_pos);
                }
                return false;
            case LexerAtomKind::lparen:
                return match_sequence(atoms, atom_idx + 1, atom.match_index, atom.paren_depth, pos, out_pos);
            default:
                out_pos = pos;
                return true;
        }
    }

    // Matches one alternative branch [seq_start, seq_end) with backtracking over *, +, ?, *?, +?, ??
    [[nodiscard]] constexpr bool match_branch(
        const auto& atoms,
        size_t idx,
        size_t seq_end,
        size_t pos,
        size_t& out_pos
    ) const noexcept {
        if (idx >= seq_end) {
            out_pos = pos;
            return true;
        }

        const auto& atom = atoms[idx];
        size_t next_idx = (atom.kind == LexerAtomKind::lparen) ? (atom.match_index + 1) : (idx + 1);
        AtomQuantifier q = atom.quantifier;

        if (q == AtomQuantifier::once) {
            size_t mid_pos = pos;
            if (!match_single_atom(atoms, idx, pos, mid_pos)) return false;
            return match_branch(atoms, next_idx, seq_end, mid_pos, out_pos);
        }

        if (q == AtomQuantifier::optional) {
            if (atom.non_greedy) {
                if (match_branch(atoms, next_idx, seq_end, pos, out_pos)) return true;
                size_t mid_pos = pos;
                if (match_single_atom(atoms, idx, pos, mid_pos)) {
                    return match_branch(atoms, next_idx, seq_end, mid_pos, out_pos);
                }
                return false;
            }
            size_t mid_pos = pos;
            if (match_single_atom(atoms, idx, pos, mid_pos)) {
                if (match_branch(atoms, next_idx, seq_end, mid_pos, out_pos)) return true;
            }
            return match_branch(atoms, next_idx, seq_end, pos, out_pos);
        }

        // Greedy (*, +) or non-greedy (*?, +?) repetition with backtracking
        size_t min_reps = (q == AtomQuantifier::plus) ? 1 : 0;

        if (atom.non_greedy) {
            size_t cur = pos;
            size_t reps = 0;
            while (reps < min_reps) {
                size_t next_pos = cur;
                if (!match_single_atom(atoms, idx, cur, next_pos) || next_pos == cur) return false;
                cur = next_pos;
                ++reps;
            }
            while (true) {
                if (match_branch(atoms, next_idx, seq_end, cur, out_pos)) {
                    return true;
                }
                size_t next_pos = cur;
                if (!match_single_atom(atoms, idx, cur, next_pos) || next_pos == cur) break;
                cur = next_pos;
            }
            return false;
        }

        cairns::fixed_stack<size_t, 512> rep_positions{};
        rep_positions.push(pos);

        size_t cur = pos;
        while (rep_positions.size() < 512) {
            size_t next_pos = cur;
            if (!match_single_atom(atoms, idx, cur, next_pos) || next_pos == cur) break;
            rep_positions.push(next_pos);
            cur = next_pos;
        }

        while (rep_positions.size() > min_reps) {
            size_t try_pos = rep_positions.back();
            rep_positions.pop();
            if (match_branch(atoms, next_idx, seq_end, try_pos, out_pos)) {
                return true;
            }
        }
        return false;
    }

    // Matches [group_start, group_end) split by top-level '|' at target_depth
    [[nodiscard]] constexpr bool match_sequence(
        const auto& atoms,
        size_t group_start,
        size_t group_end,
        uint16_t target_depth,
        size_t pos,
        size_t& out_pos
    ) const noexcept {
        size_t branch_start = group_start;
        while (branch_start <= group_end) {
            size_t alt_idx = find_next_alt(atoms, branch_start, group_end, target_depth);
            if (match_branch(atoms, branch_start, alt_idx, pos, out_pos)) {
                return true;
            }
            if (alt_idx >= group_end) break;
            branch_start = alt_idx + 1;
        }
        return false;
    }

    [[nodiscard]] constexpr bool match_rule_at(size_t rule_idx, size_t pos, size_t& out_pos) const noexcept {
        const auto& atoms = rules_[rule_idx].atoms;
        return match_sequence(atoms, 0, atoms.size(), 0, pos, out_pos);
    }

public:
    struct iterator {
        using iterator_concept = std::input_iterator_tag;
        using value_type       = LexerToken<TokenKind>;
        using difference_type  = std::ptrdiff_t;

        LexerStream* stream_{nullptr};
        LexerToken<TokenKind> current_{};

        constexpr iterator() noexcept = default;

        constexpr explicit iterator(LexerStream* stream) noexcept
            : stream_(stream) {
            if (stream_ != nullptr) {
                current_ = stream_->next();
            }
        }

        [[nodiscard]] constexpr const LexerToken<TokenKind>& operator*() const noexcept {
            return current_;
        }

        [[nodiscard]] constexpr const LexerToken<TokenKind>* operator->() const noexcept {
            return &current_;
        }

        constexpr iterator& operator++() noexcept {
            if (stream_ != nullptr) {
                current_ = stream_->next();
            }
            return *this;
        }

        constexpr void operator++(int) noexcept {
            ++(*this);
        }

        [[nodiscard]] constexpr bool operator==(std::default_sentinel_t) const noexcept {
            return stream_ == nullptr || current_.is_eof();
        }
    };

    [[nodiscard]] constexpr iterator begin() noexcept {
        return iterator{this};
    };

    [[nodiscard]] constexpr std::default_sentinel_t end() const noexcept {
        return std::default_sentinel;
    };

    constexpr LexerStream(
        const RuleTable& rules,
        std::u8string_view grammar_src,
        std::u8string_view input,
        bool include_hidden=false
    ) noexcept
        : rules_(rules), grammar_src_(grammar_src), input_(input), include_hidden (include_hidden) {}

        template <size_t MaxRules, size_t MaxAtomsPerRule>
    constexpr LexerStream(
        const CompiledLexer<TokenKind, MaxRules, MaxAtomsPerRule>& compiled,
        std::u8string_view grammar_src,
        std::u8string_view input,
        bool include_hidden=false
    ) noexcept
        : LexerStream(compiled.rules, grammar_src, input, include_hidden) {}
    
    [[nodiscard]] constexpr bool eof() const noexcept {
        return cursor_ >= input_.size();
    }

    [[nodiscard]] constexpr LexerToken<TokenKind> next() noexcept {
        while (cursor_ < input_.size()) {
            size_t best_len = 0;
            size_t best_rule = rules_.size();

            char8_t lead = input_[cursor_];
            const auto& candidates = (static_cast<uint8_t>(lead) < 128)
                ? rules_.ascii_dispatch[static_cast<uint8_t>(lead)]
                : rules_.non_ascii_dispatch;

            for (size_t r = 0; r < rules_.size(); ++r) {
                if (!candidates[r]) continue; // O(1) bit check skips ~95% of rules immediately
                size_t end_pos = cursor_;
                if (match_rule_at(r, cursor_, end_pos)) {
                    size_t matched_len = end_pos - cursor_;
                    if (matched_len > best_len) {
                        best_len = matched_len;
                        best_rule = r;
                    }
                }
            }

            if (best_len == 0 || best_rule >= rules_.size()) {
                // Unrecognized byte: advance 1 byte and return fallback token
                size_t start = cursor_++;
                return LexerToken<TokenKind>{
                    .kind       = TokenKind{},
                    .rule_index = 0xFFFF,
                    .start      = start,
                    .end        = cursor_,
                    .text       = input_.substr(start, 1)
                };
            }

            size_t tok_start = cursor_;
            cursor_ += best_len;
            const auto& matched = rules_[best_rule];

            if (matched.is_skip || (!include_hidden && matched.is_hidden)) {
                continue;
            }

            for (size_t c = 0; c < matched.commands.size(); ++c) {
                if (matched.commands[c].kind == LexerCommandKind::pop_mode && !mode_stack_.empty()) {
                    mode_stack_.pop();
                } else if (matched.commands[c].kind == LexerCommandKind::push_mode) {
                    mode_stack_.push(matched.commands[c].arg_start);
                }
            }

            if (matched.is_skip) {
                continue; // Transparently skip Whitespace / comments
            }

            return LexerToken<TokenKind>{
                .kind       = matched.token,
                .rule_index = static_cast<uint16_t>(best_rule),
                .start      = tok_start,
                .end        = cursor_,
                .text       = input_.substr(tok_start, best_len)
                };
            }
            return LexerToken{
            .kind  = TokenKind{},
            .start = cursor_,
            .end   = cursor_,
            .text  = {}
            };
        }
    };

    template <typename TokenKind, size_t MaxRules, size_t MaxAtomsPerRule>
    LexerStream(
        const CompiledLexer<TokenKind, MaxRules, MaxAtomsPerRule>&,
        std::u8string_view,
        std::u8string_view,
        bool = false
    ) -> LexerStream<
        TokenKind,
        CompiledLexer<TokenKind, MaxRules, MaxAtomsPerRule>
    >;

} // namespace sylvanmats::primeval
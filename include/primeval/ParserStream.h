#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <type_traits>

#include <cairns/fixed_stack.h>
#include "LexerStream.h"
#include "ParserGenerator.h"

namespace sylvanmats::primeval {

// --- 1. Built-in Zero-Allocation Cairns CST Collector Visitor ---

struct cst_node {
    uint16_t rule_id{0};    // Non-zero for parser rules; 0 for terminal token leaves
    uint16_t token_kind{0}; // Non-zero for terminal token leaves; 0 for parser rules
    size_t start{0};        // Byte offset in input_
    size_t end{0};          // Byte offset in input_
};

struct cst_edge {
    size_t source{0};
    size_t target{0};
};

template <
    size_t MaxNodes = 2048,
    size_t MaxEdges = 2048,
    size_t MaxDepth = 128,
    bool CollapseChains = false
>
struct cst_collector {
    using CSTType = std::tuple<
        cairns::fixed_stack<std::tuple<size_t, cst_node>, MaxNodes>,
        cairns::fixed_stack<cst_edge, MaxEdges>
    >;

    struct Frame {
        size_t vertex_idx{0};
        size_t first_child_vertex{0};
        uint16_t child_count{0};
        uint16_t direct_token_count{0};
    };

    cairns::fixed_stack<std::tuple<size_t, cst_node>, MaxNodes> vertices{};
    cairns::fixed_stack<cst_edge, MaxEdges> edges{};
    cairns::fixed_stack<Frame, MaxDepth> parent_stack{};

    template <typename TokenKind>
    constexpr void on_enter_rule(uint16_t rule_id, const LexerToken<TokenKind>& tok) noexcept {
        size_t idx = vertices.size();
        vertices.emplace(idx, cst_node{
            .rule_id    = rule_id,
            .token_kind = 0,
            .start      = tok.start,
            .end        = tok.start
        });

        if (!parent_stack.empty()) {
            auto& parent = parent_stack.back();
            if (parent.child_count == 0) {
                parent.first_child_vertex = idx;
            }
            parent.child_count++;
        }

        parent_stack.push(Frame{.vertex_idx = idx});
    }

    template <typename TokenKind>
    constexpr void on_token(const LexerToken<TokenKind>& tok) noexcept {
        size_t idx = vertices.size();
        vertices.emplace(idx, cst_node{
            .rule_id    = 0,
            .token_kind = static_cast<uint16_t>(tok.kind),
            .start      = tok.start,
            .end        = tok.end
        });

        if (!parent_stack.empty()) {
            auto& parent = parent_stack.back();
            if (parent.child_count == 0) {
                parent.first_child_vertex = idx;
            }
            parent.child_count++;
            parent.direct_token_count++;
            edges.push(cst_edge{.source = parent.vertex_idx, .target = idx});
            std::get<1>(vertices[parent.vertex_idx]).end = tok.end;
        }
    }

    template <typename TokenKind>
    constexpr void on_exit_rule(uint16_t /*rule_id*/, const LexerToken<TokenKind>& last_tok) noexcept {
        if (parent_stack.empty()) return;

        Frame frame = parent_stack.back();
        parent_stack.pop();

        auto& node = std::get<1>(vertices[frame.vertex_idx]);
        if (last_tok.end >= node.start) {
            node.end = last_tok.end;
        }

        if constexpr (CollapseChains) {
            if (!parent_stack.empty() &&
                frame.child_count == 1 &&
                frame.direct_token_count == 0 &&
                frame.first_child_vertex == frame.vertex_idx + 1) {

                // Child already reparented any of its own edges to frame.vertex_idx when it exited!
                std::get<1>(vertices[frame.vertex_idx]) = std::get<1>(vertices[frame.first_child_vertex]);
                vertices.pop();
            }
        }

        // Emit the single edge to our parent now that frame.vertex_idx holds the final surviving node
        if (!parent_stack.empty()) {
            size_t parent_idx = parent_stack.back().vertex_idx;
            edges.push(cst_edge{.source = parent_idx, .target = frame.vertex_idx});
            std::get<1>(vertices[parent_idx]).end = std::get<1>(vertices[frame.vertex_idx]).end;
        }
    }

    [[nodiscard]] constexpr CSTType result() const noexcept {
        return CSTType{vertices, edges};
    }
};

// --- 2. Backtracking-Safe Speculative Event Buffer ---

enum class ParseEventKind : unsigned char {
    enter_rule = 0,
    exit_rule,
    consume_token
};

struct ParseEvent {
    ParseEventKind kind{};
    uint16_t id{0};
    size_t token_pos{0};
};

// --- 3. Visitor-Driven Zero-Allocation ParserStream ---

template <
    typename CompiledParserType,
    typename TokenKind = uint16_t,
    size_t MaxTokens = 2048,
    size_t MaxChoices = 4096
>
class ParserStream {
private:
    const CompiledParserType& parser_;
    cairns::fixed_stack<LexerToken<TokenKind>, MaxTokens> tokens_{};
    cairns::fixed_stack<uint16_t, MaxChoices> choices_{};
    size_t replay_cursor_{0};
    size_t max_furthest_pos_{0};

    [[nodiscard]] constexpr LexerToken<TokenKind> token_at(size_t pos) const noexcept {
        if (pos < tokens_.size()) return tokens_[pos];
        return tokens_.back();
    }

    constexpr void truncate_choices(size_t target) noexcept {
        while (choices_.size() > target) choices_.pop();
    }

    [[nodiscard]] static constexpr size_t find_next_alt(
        const auto& atoms, size_t idx, size_t group_end, uint16_t target_depth
    ) noexcept {
        for (size_t k = idx; k < group_end; ++k) {
            if (atoms[k].kind == ParserAtomKind::alt && atoms[k].paren_depth == target_depth) return k;
        }
        return group_end;
    }

    // --- Phase 1: Pure Recognition (Records only winning branch/rep choices) ---

    [[nodiscard]] constexpr bool match_single_atom(
        const auto& atoms, size_t atom_idx, size_t pos, size_t& out_pos
    ) noexcept {
        const auto& atom = atoms[atom_idx];
        switch (atom.kind) {
            case ParserAtomKind::eof_token:
                if (token_at(pos).is_eof()) { out_pos = pos; return true; }
                return false;
            case ParserAtomKind::terminal: {
                const auto& tok = token_at(pos);
                if (!tok.is_eof() && static_cast<uint16_t>(tok.kind) == atom.symbol_id) {
                    out_pos = pos + 1;
                    if (out_pos > max_furthest_pos_) max_furthest_pos_ = out_pos;
                    return true;
                }
                return false;
            }
            case ParserAtomKind::nonterminal:
                return match_rule(atom.symbol_id, pos, out_pos);
            case ParserAtomKind::lparen:
                return match_sequence(atoms, atom_idx + 1, atom.match_index, atom.paren_depth, pos, out_pos);
            default:
                out_pos = pos;
                return true;
        }
    }

    [[nodiscard]] constexpr bool match_branch(
        const auto& atoms, size_t idx, size_t seq_end, size_t pos, size_t& out_pos
    ) noexcept {
        if (idx >= seq_end) { out_pos = pos; return true; }

        const auto& atom = atoms[idx];
        size_t next_idx = (atom.kind == ParserAtomKind::lparen) ? (atom.match_index + 1) : (idx + 1);
        AtomQuantifier q = atom.quantifier;

        if (q == AtomQuantifier::once) {
            size_t mid_pos = pos;
            if (!match_single_atom(atoms, idx, pos, mid_pos)) return false;
            return match_branch(atoms, next_idx, seq_end, mid_pos, out_pos);
        }

        if (q == AtomQuantifier::optional) {
            size_t choice_slot = choices_.size();
            choices_.push(0);
            if (atom.non_greedy) {
                choices_[choice_slot] = 0;
                if (match_branch(atoms, next_idx, seq_end, pos, out_pos)) return true;
                truncate_choices(choice_slot + 1);
                choices_[choice_slot] = 1;
                size_t mid_pos = pos;
                if (match_single_atom(atoms, idx, pos, mid_pos) &&
                    match_branch(atoms, next_idx, seq_end, mid_pos, out_pos)) return true;
                truncate_choices(choice_slot);
                return false;
            }
            choices_[choice_slot] = 1;
            size_t mid_pos = pos;
            if (match_single_atom(atoms, idx, pos, mid_pos) &&
                match_branch(atoms, next_idx, seq_end, mid_pos, out_pos)) return true;
            truncate_choices(choice_slot + 1);
            choices_[choice_slot] = 0;
            if (match_branch(atoms, next_idx, seq_end, pos, out_pos)) return true;
            truncate_choices(choice_slot);
            return false;
        }

        // Repetition (*, +, *?, +?): record winning repetition count in choice_slot
        size_t min_reps = (q == AtomQuantifier::plus) ? 1 : 0;
        size_t choice_slot = choices_.size();
        choices_.push(0);

        struct RepCP { size_t token_pos; size_t choice_pos; };
        cairns::fixed_stack<RepCP, 256> cps{};
        cps.push(RepCP{pos, choices_.size()});

        size_t cur = pos;
        while (cps.size() < 256) {
            size_t saved = choices_.size();
            size_t next_pos = cur;
            if (!match_single_atom(atoms, idx, cur, next_pos) || next_pos == cur) {
                truncate_choices(saved);
                break;
            }
            cps.push(RepCP{next_pos, choices_.size()});
            cur = next_pos;
        }

        if (atom.non_greedy) {
            for (size_t k = min_reps; k < cps.size(); ++k) {
                truncate_choices(cps[k].choice_pos);
                choices_[choice_slot] = static_cast<uint16_t>(k);
                if (match_branch(atoms, next_idx, seq_end, cps[k].token_pos, out_pos)) return true;
            }
        } else {
            for (size_t k = cps.size(); k > min_reps; --k) {
                size_t rep = k - 1;
                truncate_choices(cps[rep].choice_pos);
                choices_[choice_slot] = static_cast<uint16_t>(rep);
                if (match_branch(atoms, next_idx, seq_end, cps[rep].token_pos, out_pos)) return true;
            }
        }

        truncate_choices(choice_slot);
        return false;
    }

[[nodiscard]] constexpr bool match_sequence(
    const auto& atoms, size_t group_start, size_t group_end,
    uint16_t target_depth, size_t pos, size_t& out_pos
) noexcept {
    size_t first_alt = find_next_alt(atoms, group_start, group_end, target_depth);
    if (first_alt >= group_end) {
        // Single-branch group: skip choices_ push/pop completely
        return match_branch(atoms, group_start, group_end, pos, out_pos);
    }

    size_t choice_slot = choices_.size();
    choices_.push(0);

    uint16_t alt_num = 0;
    size_t branch_start = group_start;
    size_t alt_idx = first_alt;
    while (branch_start <= group_end) {
        truncate_choices(choice_slot + 1);
        choices_[choice_slot] = alt_num;
        if (match_branch(atoms, branch_start, alt_idx, pos, out_pos)) {
            return true;
        }
        if (alt_idx >= group_end) break;
        branch_start = alt_idx + 1;
        alt_idx = find_next_alt(atoms, branch_start, group_end, target_depth);
        ++alt_num;
    }
    truncate_choices(choice_slot);
    return false;
}

template <typename Visitor>
constexpr void emit_sequence(
    const auto& atoms, size_t group_start, size_t group_end,
    uint16_t target_depth, size_t& pos, Visitor& visitor
) const noexcept {
    size_t first_alt = find_next_alt(atoms, group_start, group_end, target_depth);
    if (first_alt >= group_end) {
        emit_branch(atoms, group_start, group_end, pos, visitor);
        return;
    }

    uint16_t chosen_alt = choices_[const_cast<ParserStream*>(this)->replay_cursor_++];
    uint16_t alt_num = 0;
    size_t branch_start = group_start;
    size_t alt_idx = first_alt;
    while (branch_start <= group_end) {
        if (alt_num == chosen_alt) {
            emit_branch(atoms, branch_start, alt_idx, pos, visitor);
            return;
        }
        if (alt_idx >= group_end) break;
        branch_start = alt_idx + 1;
        alt_idx = find_next_alt(atoms, branch_start, group_end, target_depth);
        ++alt_num;
    }
}

[[nodiscard]] constexpr bool match_rule(uint16_t rule_id, size_t pos, size_t& out_pos) noexcept {
    const auto* rule = parser_.find_rule(rule_id);
    if (rule == nullptr) return false;

    const auto& tok = token_at(pos);
    uint16_t lookahead = tok.is_eof() ? 0 : static_cast<uint16_t>(tok.kind);

    if (!rule->nullable && lookahead < 256 && !rule->first_tokens[lookahead]) {
        return false; // O(1) whole-rule rejection
    }

    // Fast path: single top-level alternative needs no choice_slot on choices_
    if (!rule->has_top_level_alts) {
        if (rule->top_branches.empty()) {
            out_pos = pos;
            return true;
        }
        const auto& br = rule->top_branches[0];
        return match_branch(rule->atoms, br.start_atom, br.end_atom, pos, out_pos);
    }

    // Multi-alternative path: prune non-matching branches via br.first_tokens
    size_t choice_slot = choices_.size();
    choices_.push(0);

    for (uint16_t b = 0; b < static_cast<uint16_t>(rule->top_branches.size()); ++b) {
        const auto& br = rule->top_branches[b];
        if (!br.nullable && lookahead < 256 && !br.first_tokens[lookahead]) {
            continue; // Skip entire alternative in 1 CPU bit-test!
        }
        truncate_choices(choice_slot + 1);
        choices_[choice_slot] = b;
        if (match_branch(rule->atoms, br.start_atom, br.end_atom, pos, out_pos)) {
            return true;
        }
    }

    truncate_choices(choice_slot);
    return false;
}

    // --- Phase 2: Zero-Backtracking Deterministic Visitor Emission ---

    template <typename Visitor>
    constexpr void emit_single_atom(
        const auto& atoms, size_t atom_idx, size_t& pos, Visitor& visitor
    ) const noexcept {
        const auto& atom = atoms[atom_idx];
        switch (atom.kind) {
            case ParserAtomKind::terminal: {
                if constexpr (requires { visitor.on_token(token_at(pos)); }) {
                    visitor.on_token(token_at(pos));
                }
                ++pos;
                break;
            }
            case ParserAtomKind::nonterminal:
                emit_rule(atom.symbol_id, pos, visitor);
                break;
            case ParserAtomKind::lparen:
                emit_sequence(atoms, atom_idx + 1, atom.match_index, atom.paren_depth, pos, visitor);
                break;
            default:
                break;
        }
    }

    template <typename Visitor>
    constexpr void emit_branch(
        const auto& atoms, size_t idx, size_t seq_end, size_t& pos, Visitor& visitor
    ) const noexcept {
        while (idx < seq_end) {
            const auto& atom = atoms[idx];
            size_t next_idx = (atom.kind == ParserAtomKind::lparen) ? (atom.match_index + 1) : (idx + 1);
            if (atom.quantifier == AtomQuantifier::once) {
                emit_single_atom(atoms, idx, pos, visitor);
            } else {
                uint16_t reps = choices_[const_cast<ParserStream*>(this)->replay_cursor_++];
                for (uint16_t r = 0; r < reps; ++r) {
                    emit_single_atom(atoms, idx, pos, visitor);
                }
            }
            idx = next_idx;
        }
    }

template <typename Visitor>
constexpr void emit_rule(uint16_t rule_id, size_t& pos, Visitor& visitor) const noexcept {
    const auto* rule = parser_.find_rule(rule_id);
    if (rule == nullptr) return;
    if constexpr (requires { visitor.on_enter_rule(rule_id, token_at(pos)); }) {
        visitor.on_enter_rule(rule_id, token_at(pos));
    }

    if (!rule->has_top_level_alts) {
        if (!rule->top_branches.empty()) {
            const auto& br = rule->top_branches[0];
            emit_branch(rule->atoms, br.start_atom, br.end_atom, pos, visitor);
        }
    } else {
        uint16_t chosen_b = choices_[const_cast<ParserStream*>(this)->replay_cursor_++];
        if (chosen_b < rule->top_branches.size()) {
            const auto& br = rule->top_branches[chosen_b];
            emit_branch(rule->atoms, br.start_atom, br.end_atom, pos, visitor);
        }
    }

    if constexpr (requires { visitor.on_exit_rule(rule_id, token_at(pos > 0 ? pos - 1 : pos)); }) {
        visitor.on_exit_rule(rule_id, token_at(pos > 0 ? pos - 1 : pos));
    }
}

public:
    template <typename LexerStreamType>
constexpr ParserStream(const CompiledParserType& parser, LexerStreamType& lexer_stream) noexcept
: parser_(parser) {
while (tokens_.size() + 1 < MaxTokens) {
auto tok = lexer_stream.next();
tokens_.push(tok);
if (tok.is_eof()) break;
}
if (tokens_.empty() || !tokens_.back().is_eof()) {
tokens_.push(LexerToken<TokenKind>{});
}
}

[[nodiscard]] constexpr bool recognize(uint16_t start_rule_id) noexcept {
    truncate_choices(0);
    max_furthest_pos_ = 0;
    size_t end_pos = 0;
    return match_rule(start_rule_id, 0, end_pos);
}

template <typename Visitor>
[[nodiscard]] constexpr bool parse(uint16_t start_rule_id, Visitor& visitor) noexcept {
    if (!recognize(start_rule_id)) {
        return false;
    }
    if constexpr (!std::is_empty_v<std::remove_cvref_t<Visitor>>) {
        replay_cursor_ = 0;
        size_t emit_pos = 0;
        emit_rule(start_rule_id, emit_pos, visitor);
    }
    return true;
}

[[nodiscard]] constexpr auto parse_cst(uint16_t start_rule_id, bool& ok) noexcept {
cst_collector<4096, 4096, 256> collector{};
ok = parse(start_rule_id, collector);
return collector.result();
}
[[nodiscard]] constexpr auto parse_ast(uint16_t start_rule_id, bool& ok) noexcept {
    cst_collector<4096, 4096, 256, true> collector{};
    ok = parse(start_rule_id, collector);
    return collector.result();
}
[[nodiscard]] constexpr size_t furthest_token_index() const noexcept { return max_furthest_pos_; }
[[nodiscard]] constexpr LexerToken<TokenKind> furthest_token() const noexcept { return token_at(max_furthest_pos_); }
};

template <typename CompiledParserType, typename TokenKind, typename RuleTable>
ParserStream(const CompiledParserType&, LexerStream<TokenKind, RuleTable>&)
    -> ParserStream<CompiledParserType, TokenKind>;

} // namespace sylvanmats::primeval

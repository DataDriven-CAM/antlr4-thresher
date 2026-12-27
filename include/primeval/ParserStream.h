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

template <size_t MaxNodes = 2048, size_t MaxEdges = 2048, size_t MaxDepth = 128>
struct cst_collector {
    using CSTType = std::tuple<
        cairns::fixed_stack<std::tuple<size_t, cst_node>, MaxNodes>,
        cairns::fixed_stack<cst_edge, MaxEdges>
    >;

    cairns::fixed_stack<std::tuple<size_t, cst_node>, MaxNodes> vertices{};
    cairns::fixed_stack<cst_edge, MaxEdges> edges{};
    cairns::fixed_stack<size_t, MaxDepth> parent_stack{};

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
            edges.push(cst_edge{.source = parent_stack.back(), .target = idx});
        }
        parent_stack.push(idx);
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
            edges.push(cst_edge{.source = parent_stack.back(), .target = idx});
            std::get<1>(vertices[parent_stack.back()]).end = tok.end;
        }
    }

    template <typename TokenKind>
    constexpr void on_exit_rule(uint16_t /*rule_id*/, const LexerToken<TokenKind>& last_tok) noexcept {
        if (!parent_stack.empty()) {
            size_t node_idx = parent_stack.back();
            parent_stack.pop();
            if (last_tok.end >= std::get<1>(vertices[node_idx]).start) {
                std::get<1>(vertices[node_idx]).end = last_tok.end;
            }
            if (!parent_stack.empty()) {
                std::get<1>(vertices[parent_stack.back()]).end = std::get<1>(vertices[node_idx]).end;
            }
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
    size_t MaxTokens = 1024,
    size_t MaxEvents = 32768
>
class ParserStream {
private:
    const CompiledParserType& parser_;
    cairns::fixed_stack<LexerToken<TokenKind>, MaxTokens> tokens_{};
    cairns::fixed_stack<ParseEvent, MaxEvents> events_{};
    size_t max_furthest_pos_{0};

    [[nodiscard]] constexpr LexerToken<TokenKind> token_at(size_t pos) const noexcept {
        if (pos < tokens_.size()) {
            return tokens_[pos];
        }
        return tokens_.back(); // EOF sentinel
    }

    constexpr void truncate_events(size_t target_size) noexcept {
        while (events_.size() > target_size) {
            events_.pop();
        }
    }

    [[nodiscard]] static constexpr size_t find_next_alt(
        const auto& atoms,
        size_t idx,
        size_t group_end,
        uint16_t target_depth
    ) noexcept {
        for (size_t k = idx; k < group_end; ++k) {
            if (atoms[k].kind == ParserAtomKind::alt && atoms[k].paren_depth == target_depth) {
                return k;
            }
        }
        return group_end;
    }

    [[nodiscard]] constexpr bool match_single_atom(
        const auto& atoms,
        size_t atom_idx,
        size_t pos,
        size_t& out_pos
    ) noexcept {
        const auto& atom = atoms[atom_idx];
        switch (atom.kind) {
            case ParserAtomKind::eof_token: {
                if (token_at(pos).is_eof()) {
                    out_pos = pos;
                    return true;
                }
                return false;
            }
            case ParserAtomKind::terminal: {
                const auto& tok = token_at(pos);
                if (!tok.is_eof() && static_cast<uint16_t>(tok.kind) == atom.symbol_id) {
                    events_.push(ParseEvent{
                        .kind      = ParseEventKind::consume_token,
                        .id        = atom.symbol_id,
                        .token_pos = pos
                    });
                    out_pos = pos + 1;
                    if (out_pos > max_furthest_pos_) max_furthest_pos_ = out_pos;
                    return true;
                }
                return false;
            }
            case ParserAtomKind::nonterminal: {
                return parse_rule(atom.symbol_id, pos, out_pos);
            }
            case ParserAtomKind::lparen: {
                return match_sequence(atoms, atom_idx + 1, atom.match_index, atom.paren_depth, pos, out_pos);
            }
            default:
                out_pos = pos;
                return true;
        }
    }

    [[nodiscard]] constexpr bool match_branch(
        const auto& atoms,
        size_t idx,
        size_t seq_end,
        size_t pos,
        size_t& out_pos
    ) noexcept {
        if (idx >= seq_end) {
            out_pos = pos;
            return true;
        }

        const auto& atom = atoms[idx];
        size_t next_idx = (atom.kind == ParserAtomKind::lparen) ? (atom.match_index + 1) : (idx + 1);
        AtomQuantifier q = atom.quantifier;

        if (q == AtomQuantifier::once) {
            size_t mid_pos = pos;
            if (!match_single_atom(atoms, idx, pos, mid_pos)) return false;
            return match_branch(atoms, next_idx, seq_end, mid_pos, out_pos);
        }

        if (q == AtomQuantifier::optional) {
            size_t saved_events = events_.size();
            if (atom.non_greedy) {
                if (match_branch(atoms, next_idx, seq_end, pos, out_pos)) return true;
                truncate_events(saved_events);
                size_t mid_pos = pos;
                if (match_single_atom(atoms, idx, pos, mid_pos)) {
                    if (match_branch(atoms, next_idx, seq_end, mid_pos, out_pos)) return true;
                }
                truncate_events(saved_events);
                return false;
            }

            size_t mid_pos = pos;
            if (match_single_atom(atoms, idx, pos, mid_pos)) {
                if (match_branch(atoms, next_idx, seq_end, mid_pos, out_pos)) return true;
            }
            truncate_events(saved_events);
            return match_branch(atoms, next_idx, seq_end, pos, out_pos);
        }

        // Greedy (*, +) or non-greedy (*?, +?) repetition with event rollback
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
                size_t saved_events = events_.size();
                if (match_branch(atoms, next_idx, seq_end, cur, out_pos)) return true;
                truncate_events(saved_events);

                size_t next_pos = cur;
                if (!match_single_atom(atoms, idx, cur, next_pos) || next_pos == cur) break;
                cur = next_pos;
            }
            return false;
        }

        struct RepCheckpoint {
            size_t token_pos;
            size_t event_pos;
        };

        cairns::fixed_stack<RepCheckpoint, 128> checkpoints{};
        checkpoints.push(RepCheckpoint{.token_pos = pos, .event_pos = events_.size()});

        size_t cur = pos;
        while (checkpoints.size() < 128) {
            size_t saved_events = events_.size();
            size_t next_pos = cur;
            if (!match_single_atom(atoms, idx, cur, next_pos) || next_pos == cur) {
                truncate_events(saved_events);
                break;
            }
            checkpoints.push(RepCheckpoint{.token_pos = next_pos, .event_pos = events_.size()});
            cur = next_pos;
        }

        while (checkpoints.size() > min_reps) {
            RepCheckpoint cp = checkpoints.back();
            checkpoints.pop();
            truncate_events(cp.event_pos);
            if (match_branch(atoms, next_idx, seq_end, cp.token_pos, out_pos)) {
                return true;
            }
        }
        return false;
    }

[[nodiscard]] constexpr bool match_sequence(
    const auto& atoms,
    size_t group_start,
    size_t group_end,
    uint16_t target_depth,
    size_t pos,
    size_t& out_pos
) noexcept {
    size_t branch_start = group_start;
    while (branch_start <= group_end) {
        size_t saved_events = events_.size();
        size_t alt_idx = find_next_alt(atoms, branch_start, group_end, target_depth);
        if (match_branch(atoms, branch_start, alt_idx, pos, out_pos)) {
        return true;
        }
        truncate_events(saved_events);
        if (alt_idx >= group_end) break;
            branch_start = alt_idx + 1;
    }
    return false;
};

[[nodiscard]] constexpr bool parse_rule(uint16_t rule_id, size_t pos, size_t& out_pos) noexcept {
    const auto* rule = parser_.find_rule(rule_id);
    if (rule == nullptr) return false;
    size_t saved_events = events_.size();
    events_.push(ParseEvent{
    .kind      = ParseEventKind::enter_rule,
    .id        = rule_id,
    .token_pos = pos
    });
    if (match_sequence(rule->atoms, 0, rule->atoms.size(), 0, pos, out_pos)) {
    events_.push(ParseEvent{
    .kind      = ParseEventKind::exit_rule,
    .id        = rule_id,
    .token_pos = (out_pos > 0 ? out_pos - 1 : pos)
    });
    return true;
};

truncate_events(saved_events);
    return false;
};

    template <typename Visitor>
    constexpr void replay_events(Visitor& visitor) const noexcept {
        for (size_t i = 0; i < events_.size(); ++i) {
            const auto& ev = events_[i];
            if (ev.kind == ParseEventKind::enter_rule) {
                if constexpr (requires { visitor.on_enter_rule(ev.id, token_at(ev.token_pos)); }) {
                    visitor.on_enter_rule(ev.id, token_at(ev.token_pos));
                }
            } else if (ev.kind == ParseEventKind::consume_token) {
                if constexpr (requires { visitor.on_token(token_at(ev.token_pos)); }) {
                    visitor.on_token(token_at(ev.token_pos));
                }
            } else if (ev.kind == ParseEventKind::exit_rule) {
                if constexpr (requires { visitor.on_exit_rule(ev.id, token_at(ev.token_pos)); }) {
                    visitor.on_exit_rule(ev.id, token_at(ev.token_pos));
                }
            }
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
            tokens_.push(LexerToken<TokenKind>{}); // Ensure EOF sentinel is present
        }
    }

    template <typename Visitor>
    [[nodiscard]] constexpr bool parse(uint16_t start_rule_id, Visitor& visitor) noexcept {
        truncate_events(0);
        max_furthest_pos_ = 0;
        size_t end_pos = 0;
        if (!parse_rule(start_rule_id, 0, end_pos)) {
            return false;
        }
        replay_events(visitor);
        return true;
    }

    [[nodiscard]] constexpr auto parse_cst(uint16_t start_rule_id, bool& ok) noexcept {
        cst_collector<8192, 8192, 256> collector{};
        ok = parse(start_rule_id, collector);
        return collector.result();
    }

    [[nodiscard]] constexpr size_t furthest_token_index() const noexcept {
        return max_furthest_pos_;
    }

    [[nodiscard]] constexpr LexerToken<TokenKind> furthest_token() const noexcept {
        return token_at(max_furthest_pos_);
    }
};

template <typename CompiledParserType, typename TokenKind, typename RuleTable>
ParserStream(const CompiledParserType&, LexerStream<TokenKind, RuleTable>&)
    -> ParserStream<CompiledParserType, TokenKind>;

} // namespace sylvanmats::primeval

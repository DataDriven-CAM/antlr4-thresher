#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>

#include <cairns/dfs.h>
#include <cairns/fixed_stack.h>
#include <cairns/fixed_string.h>
#include <cairns/symbol_table.h>
#include <cairns/bit_set.h>
#include "metaphrase/SchemaType.h"
#include "primeval/LexerGenerator.h"

namespace sylvanmats::primeval {

enum class ParserAtomKind : unsigned char {
    terminal = 0,
    nonterminal,
    eof_token,
    alt,
    lparen,
    rparen
};

struct ParserAtom {
    ParserAtomKind kind{};
    AtomQuantifier quantifier{AtomQuantifier::once};
    bool non_greedy{false};
    uint16_t paren_depth{0};
    uint16_t match_index{0}; // lparen <-> rparen O(1) jump
    uint16_t symbol_id{0};   // Token ID (from CompiledLexer) or 1-based rule ID (in CompiledParser::symbols)
    size_t start{0};
    size_t end{0};
};

template <size_t MaxTokenKinds = 256>
struct BranchInfo {
    uint16_t start_atom{0};
    uint16_t end_atom{0};
    bool nullable{false};
    cairns::bit_set<MaxTokenKinds> first_tokens{};
};

template <size_t MaxAtomsPerRule = 128, size_t MaxTokenKinds = 256,  size_t MaxBranchesPerRule = 64>
struct CompiledParserRule {
    uint16_t rule_id{0};
    size_t name_start{0};
    size_t name_end{0};
    bool is_left_recursive{false};
    bool nullable{false};
    bool has_top_level_alts{false};
    cairns::bit_set<MaxTokenKinds> first_tokens{};
    cairns::fixed_stack<ParserAtom, MaxAtomsPerRule> atoms{};
    cairns::fixed_stack<BranchInfo<MaxTokenKinds>, MaxBranchesPerRule> top_branches{};
};

template <size_t MaxRules = 256, size_t MaxAtomsPerRule = 128>
struct CompiledParser {
    cairns::fixed_stack<CompiledParserRule<MaxAtomsPerRule>, MaxRules> rules{};
    cairns::symbol_table<MaxRules, uint16_t> symbols{};

    [[nodiscard]] constexpr const auto& operator[](size_t idx) const noexcept {
        return rules[idx];
    }

    [[nodiscard]] constexpr size_t size() const noexcept {
        return rules.size();
    }

    [[nodiscard]] constexpr bool empty() const noexcept {
        return rules.empty();
    }

    [[nodiscard]] constexpr const CompiledParserRule<MaxAtomsPerRule>* find_rule(uint16_t id) const noexcept {
        if (id == 0 || static_cast<size_t>(id) > rules.size()) {
            return nullptr;
        }
        return &rules[static_cast<size_t>(id) - 1];
    }

    template <cairns::fixed_string Name>
    [[nodiscard]] consteval uint16_t rule_id(std::u8string_view source) const {
        return symbols.template id_of<Name>(source);
    }
};

namespace detail {

template <typename CompiledLexerType>
constexpr uint16_t resolve_literal_token(
    std::u8string_view lit_text,
    std::u8string_view lexer_src,
    const CompiledLexerType& lexer
) noexcept {
    for (size_t r = 0; r < lexer.rules.size(); ++r) {
        const auto& lrule = lexer.rules[r];
        if (lrule.is_fragment || lrule.atoms.size() != 1) continue;
        if (lrule.atoms[0].kind == LexerAtomKind::literal && !lrule.atoms[0].negated) {
            std::u8string_view rule_lit =
                lexer_src.substr(lrule.atoms[0].start, lrule.atoms[0].end - lrule.atoms[0].start);
            if (rule_lit == lit_text) {
                return static_cast<uint16_t>(lrule.token);
            }
        }
    }
    return 0;
}

} // namespace detail

template <
    typename CompiledLexerType,
    size_t MaxRules = 256,
    size_t MaxAtomsPerRule = 128
>
struct parser_emitter {
    using VertexTuple = std::tuple<size_t, sylvanmats::metaphrase::g4_marker>;
    using EdgeTuple   = std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>;

    std::u8string_view parser_source{};
    std::u8string_view lexer_source{};
    const CompiledLexerType& lexer;
    std::span<const VertexTuple> vertices{};

    CompiledParser<MaxRules, MaxAtomsPerRule> out{};
    cairns::fixed_stack<CompiledParserRule<MaxAtomsPerRule>, MaxRules> raw_rules{};

    bool in_rule_rhs{false};
    bool after_pound_label{false};
    bool last_was_rbrace{false};
    size_t current_rule_vertex{0};
    cairns::fixed_stack<uint16_t, 128> paren_stack{};

    [[nodiscard]] constexpr std::u8string_view slice(const sylvanmats::metaphrase::g4_marker& m) const noexcept {
        if (m.end >= m.start && m.end <= parser_source.size()) {
            return parser_source.substr(m.start, m.end - m.start);
        }
        return {};
    }

    constexpr void on_enter(size_t u, const VertexTuple& v_data, size_t /*child_count*/) noexcept {
        using namespace sylvanmats::metaphrase;
        const auto& marker = std::get<1>(v_data);

        switch (marker.marker) {
            case CAIRN_MARKER_PARSER_RULE: {
                uint16_t id = out.symbols.intern(parser_source, marker.start, marker.end);
                CompiledParserRule<MaxAtomsPerRule> rule{};
                rule.rule_id    = id;
                rule.name_start = marker.start;
                rule.name_end   = marker.end;

                raw_rules.push(rule);
                current_rule_vertex = u;
                in_rule_rhs         = false;
                after_pound_label   = false;
                while (!paren_stack.empty()) paren_stack.pop();
                break;
            }
            case CAIRN_MARKER_COLON: {
                if (!raw_rules.empty()) {
                    in_rule_rhs       = true;
                    after_pound_label = false;
                }
                break;
            }
            case CAIRN_MARKER_POUND: {
                if (in_rule_rhs) {
                    after_pound_label = true; // Next identifier is an ANTLR4 #altLabel, not a symbol
                }
                break;
            }
            case CAIRN_MARKER_RBRACE: {
                if (in_rule_rhs) {
                    last_was_rbrace = true; // Ignore { ... } semantic predicate/action
                }
                break;
            }
            case CAIRN_MARKER_RPARENTHESE: { // '('
                if (in_rule_rhs && !raw_rules.empty()) {
                    auto& atoms = raw_rules.back().atoms;
                    uint16_t open_idx = static_cast<uint16_t>(atoms.size());
                    atoms.push(ParserAtom{
                        .kind        = ParserAtomKind::lparen,
                        .paren_depth = static_cast<uint16_t>(paren_stack.size() + 1),
                        .start       = marker.start,
                        .end         = marker.end
                    });
                    paren_stack.push(open_idx);
                    after_pound_label = false;
                }
                break;
            }
            case CAIRN_MARKER_LPARENTHESE: { // ')'
                if (in_rule_rhs && !raw_rules.empty() && !paren_stack.empty()) {
                    auto& atoms = raw_rules.back().atoms;
                    uint16_t open_idx  = paren_stack.back();
                    paren_stack.pop();
                    uint16_t close_idx = static_cast<uint16_t>(atoms.size());

                    atoms[open_idx].match_index = close_idx;
                    atoms.push(ParserAtom{
                        .kind        = ParserAtomKind::rparen,
                        .paren_depth = static_cast<uint16_t>(paren_stack.size() + 1),
                        .match_index = open_idx,
                        .start       = marker.start,
                        .end         = marker.end
                    });
                }
                break;
            }
            case CAIRN_MARKER_QUESTION_MARK:
            case CAIRN_MARKER_STAR:
            case CAIRN_MARKER_PLUS: {
                if (marker.marker == CAIRN_MARKER_QUESTION_MARK && last_was_rbrace) {
                    last_was_rbrace = false; // Consume '?' belonging to '{ ... }?' semantic predicate
                    break;
                }
                last_was_rbrace = false;
                if (in_rule_rhs && !raw_rules.empty() && !raw_rules.back().atoms.empty()) {
                    auto& atoms = raw_rules.back().atoms;
                    auto& last  = atoms.back();

                    if (marker.marker == CAIRN_MARKER_QUESTION_MARK && last.quantifier != AtomQuantifier::once) {
                        last.non_greedy = true;
                        if (last.kind == ParserAtomKind::rparen && last.match_index < atoms.size()) {
                            atoms[last.match_index].non_greedy = true;
                        }
                    } else {
                        AtomQuantifier q = AtomQuantifier::optional;
                        if (marker.marker == CAIRN_MARKER_STAR) q = AtomQuantifier::star;
                        if (marker.marker == CAIRN_MARKER_PLUS) q = AtomQuantifier::plus;
                        last.quantifier = q;
                        if (last.kind == ParserAtomKind::rparen && last.match_index < atoms.size()) {
                            atoms[last.match_index].quantifier = q;
                        }
                    }
                }
                break;
            }
            case CAIRN_MARKER_ALT: {
                if (in_rule_rhs && !raw_rules.empty()) {
                    after_pound_label = false;
                    raw_rules.back().atoms.push(ParserAtom{
                        .kind        = ParserAtomKind::alt,
                        .paren_depth = static_cast<uint16_t>(paren_stack.size()),
                        .start       = marker.start,
                        .end         = marker.end
                    });
                }
                break;
            }
            case CAIRN_MARKER_IDENTIFIER: {
                if (!in_rule_rhs || raw_rules.empty()) break;
                if (after_pound_label) {
                    after_pound_label = false;
                    break;
                }

                std::u8string_view text = slice(marker);
                if (text.empty()) break;

                if (text == u8"EOF") {
                    raw_rules.back().atoms.push(ParserAtom{
                        .kind        = ParserAtomKind::eof_token,
                        .paren_depth = static_cast<uint16_t>(paren_stack.size()),
                        .symbol_id   = 0,
                        .start       = marker.start,
                        .end         = marker.end
                    });
                } else if (text[0] >= u8'A' && text[0] <= u8'Z') {
                    uint16_t tok_id = lexer.symbols.find(lexer_source, text);
                    raw_rules.back().atoms.push(ParserAtom{
                        .kind        = ParserAtomKind::terminal,
                        .paren_depth = static_cast<uint16_t>(paren_stack.size()),
                        .symbol_id   = tok_id,
                        .start       = marker.start,
                        .end         = marker.end
                    });
                } else if (text[0] >= u8'a' && text[0] <= u8'z') {
                    uint16_t nt_id = out.symbols.intern(parser_source, marker.start, marker.end);
                    raw_rules.back().atoms.push(ParserAtom{
                        .kind        = ParserAtomKind::nonterminal,
                        .paren_depth = static_cast<uint16_t>(paren_stack.size()),
                        .symbol_id   = nt_id,
                        .start       = marker.start,
                        .end         = marker.end
                    });
                }
                break;
            }
            case CAIRN_MARKER_LITERAL: {
                if (!in_rule_rhs || raw_rules.empty()) break;
                after_pound_label = false;
                uint16_t tok_id = detail::resolve_literal_token(slice(marker), lexer_source, lexer);
                raw_rules.back().atoms.push(ParserAtom{
                    .kind        = ParserAtomKind::terminal,
                    .paren_depth = static_cast<uint16_t>(paren_stack.size()),
                    .symbol_id   = tok_id,
                    .start       = marker.start,
                    .end         = marker.end
                });
                break;
            }
            case CAIRN_MARKER_SEMICOLON: {
                in_rule_rhs       = false;
                after_pound_label = false;
                while (!paren_stack.empty()) paren_stack.pop();
                break;
            }
            default:
                break;
        }
    }

    constexpr cairns::dfs_control on_edge(
        size_t /*u*/, size_t v, const EdgeTuple& /*e_data*/,
        size_t /*edge_idx*/, size_t /*total_edges*/
    ) noexcept {
        using namespace sylvanmats::metaphrase;
        if (v < vertices.size()) {
            auto kind = std::get<1>(vertices[v]).marker;
            if (kind == CAIRN_MARKER_LINE_COMMENT ||
                kind == CAIRN_MARKER_MULTILINE_COMMENT ||
                kind == CAIRN_MARKER_LEXER_RULE) {
                return cairns::dfs_control::prune_branch;
            }
        }
        return cairns::dfs_control::continue_dfs;
    }

    constexpr void on_exit(size_t u, const VertexTuple& /*v_data*/, size_t /*child_count*/) noexcept {
        if (u == current_rule_vertex && in_rule_rhs) {
            in_rule_rhs       = false;
            after_pound_label = false;
            while (!paren_stack.empty()) paren_stack.pop();
        }
    }

constexpr void compute_first_sets() noexcept {
    // 1. Pre-slice top-level branches once per rule
    for (size_t r = 0; r < out.rules.size(); ++r) {
        auto& rule = out.rules[r];
        size_t branch_start = 0;
        while (branch_start <= rule.atoms.size()) {
            size_t alt_idx = rule.atoms.size();
            for (size_t k = branch_start; k < rule.atoms.size(); ++k) {
                if (rule.atoms[k].kind == ParserAtomKind::alt && rule.atoms[k].paren_depth == 0) {
                    alt_idx = k;
                    break;
                }
            }
            rule.top_branches.push(BranchInfo<256>{
                .start_atom = static_cast<uint16_t>(branch_start),
                .end_atom   = static_cast<uint16_t>(alt_idx)
            });
            if (alt_idx >= rule.atoms.size()) break;
            branch_start = alt_idx + 1;
        }
        rule.has_top_level_alts = (rule.top_branches.size() > 1);
    }

    // 2. Fixed-point FIRST-set propagation across rules and top-level branches
    bool changed = true;
    size_t guard = 0;

    while (changed && guard++ < 64) {
        changed = false;

        for (size_t r = 0; r < out.rules.size(); ++r) {
            auto& rule = out.rules[r];

            auto eval_span = [&](auto& self, size_t g_start, size_t g_end, uint16_t depth,
                                 cairns::bit_set<256>& out_first) -> bool {
                bool any_branch_nullable = false;
                size_t b_start = g_start;

                while (b_start <= g_end) {
                    size_t alt_idx = g_end;
                    for (size_t k = b_start; k < g_end; ++k) {
                        if (rule.atoms[k].kind == ParserAtomKind::alt &&
                            rule.atoms[k].paren_depth == depth) {
                            alt_idx = k;
                            break;
                        }
                    }

                    bool branch_nullable = true;
                    size_t idx = b_start;
                    while (idx < alt_idx) {
                        const auto& atom = rule.atoms[idx];
                        size_t next_idx = (atom.kind == ParserAtomKind::lparen)
                            ? (atom.match_index + 1) : (idx + 1);
                        bool atom_nullable = (atom.quantifier == AtomQuantifier::optional ||
                                              atom.quantifier == AtomQuantifier::star);

                        if (atom.kind == ParserAtomKind::eof_token) {
                            if (!out_first[0]) { out_first[0] = true; changed = true; }
                        } else if (atom.kind == ParserAtomKind::terminal) {
                            if (atom.symbol_id < 256 && !out_first[atom.symbol_id]) {
                                out_first[atom.symbol_id] = true;
                                changed = true;
                            }
                        } else if (atom.kind == ParserAtomKind::nonterminal) {
                            if (const auto* target = out.find_rule(atom.symbol_id)) {
                                if (out_first.union_with(target->first_tokens)) {
                                    changed = true;
                                }
                                if (target->nullable) atom_nullable = true;
                            }
                        } else if (atom.kind == ParserAtomKind::lparen) {
                            if (self(self, idx + 1, atom.match_index, atom.paren_depth, out_first)) {
                                atom_nullable = true;
                            }
                        }

                        if (!atom_nullable) {
                            branch_nullable = false;
                            break;
                        }
                        idx = next_idx;
                    }

                    if (branch_nullable) any_branch_nullable = true;
                    if (alt_idx >= g_end) break;
                    b_start = alt_idx + 1;
                }
                return any_branch_nullable;
            };

            for (size_t b = 0; b < rule.top_branches.size(); ++b) {
                auto& br = rule.top_branches[b];
                bool br_null = eval_span(eval_span, br.start_atom, br.end_atom, 0, br.first_tokens);
                if (br_null && !br.nullable) {
                    br.nullable = true;
                    changed = true;
                }
                    if (rule.first_tokens.union_with(br.first_tokens)) {
                        changed = true;
                    }
                    if (br_null && !rule.nullable) {
                    rule.nullable = true;
                    changed = true;
                }
            }
        }
    }
}

    constexpr void finalize() noexcept {
        // 1. Place rules at index (rule_id - 1) so out.find_rule(id) is O(1)
        size_t total_syms = out.symbols.size();
        for (size_t i = 0; i < total_syms; ++i) {
            CompiledParserRule placeholder{};
            placeholder.rule_id = static_cast<uint16_t>(i + 1);
            out.rules.push(placeholder);
        }
        for (size_t i = 0; i < raw_rules.size(); ++i) {
            uint16_t id = raw_rules[i].rule_id;
            if (id > 0 && static_cast<size_t>(id) <= out.rules.size()) {
                out.rules[static_cast<size_t>(id) - 1] = raw_rules[i];
            }
        }
        // 2. Detect direct left recursion across top-level alternatives
        for (size_t r = 0; r < out.rules.size(); ++r) {
            auto& rule = out.rules[r];
            bool at_alt_start = true;
            for (size_t a = 0; a < rule.atoms.size(); ++a) {
                const auto& atom = rule.atoms[a];
                if (at_alt_start) {
                    if (atom.kind == ParserAtomKind::nonterminal && atom.symbol_id == rule.rule_id) {
                        rule.is_left_recursive = true;
                        break;
                    }
                    at_alt_start = false;
                }
                if (atom.kind == ParserAtomKind::alt && atom.paren_depth == 0) {
                    at_alt_start = true;
                }
            }
        }
        compute_first_sets();
}
};

template <size_t MaxRules = 256, size_t MaxAtomsPerRule = 128>
class ParserGenerator {
    public:
    template <size_t NP, typename ParserASTTuple, size_t NL, typename CompiledLexerType>
    static consteval auto generate(
    const char8_t (&parser_source)[NP],
    const ParserASTTuple& parser_ast,
    const char8_t (&lexer_source)[NL],
    const CompiledLexerType& lexer
    ) noexcept {
        const size_t plen = (NP > 0 && parser_source[NP - 1] == u8'\0') ? (NP - 1) : NP;
        const size_t llen = (NL > 0 && lexer_source[NL - 1] == u8'\0') ? (NL - 1) : NL;
        return generate(
            std::u8string_view{parser_source, plen},
            parser_ast,
            std::u8string_view{lexer_source, llen},
            lexer
        );
    }
    template <typename ParserASTTuple, typename CompiledLexerType>
    static consteval auto generate(
    std::u8string_view parser_source,
    const ParserASTTuple& parser_ast,
    std::u8string_view lexer_source,
    const CompiledLexerType& lexer
    ) noexcept {
        const auto& vertices = std::get<0>(parser_ast);
        const auto& edges    = std::get<1>(parser_ast);
        parser_emitter<CompiledLexerType, MaxRules, MaxAtomsPerRule> emitter{
        .parser_source = parser_source,
        .lexer_source  = lexer_source,
        .lexer         = lexer,
        .vertices      = std::span{vertices.data(), vertices.size()}
        };
        cairns::dfs(vertices, edges, emitter, 0);
        emitter.finalize();
        return emitter.out;
    }
};

}
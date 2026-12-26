#pragma once

#include <cstddef>
#include <meta>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>

#include <cairns/dfs.h>
#include <cairns/fixed_stack.h>
#include <cairns/fixed_string.h>
#include <cairns/symbol_table.h>
#include "parse/SchemaType.h"

namespace sylvanmats::primeval{

    template <typename RuleTable, cairns::fixed_string Name>
    consteval uint16_t token_id(const RuleTable& rules, std::u8string_view source) {
        std::string_view target = Name.view();
        uint16_t id = 1; // 0 reserved for EOF_TOKEN
        for (size_t i = 0; i < rules.size(); ++i) {
            if (rules[i].is_fragment) continue;
            auto raw = source.substr(rules[i].name_start, rules[i].name_end - rules[i].name_start);
            std::string_view rule_name(reinterpret_cast<const char*>(raw.data()), raw.size());
            if (rule_name == target) {
                return id;
            }
            ++id;
        }
        throw "Unknown lexer token name"; // Triggers compile-time error in consteval
    };

    enum class LexerAtomKind : unsigned char {
        literal,
        char_class,
        identifier_ref,
        dot_any,
        alt,
        lparen,
        rparen,
        star,
        plus,
        optional,
        negate,
        range_dot_dot
    };

    enum class LexerCommandKind : unsigned char {
        none = 0,
        skip,
        more,
        type,
        channel,
        mode,
        push_mode,
        pop_mode
    };

    struct LexerCommand {
        LexerCommandKind kind{LexerCommandKind::none};
        size_t arg_start{0}; // Buffer slice for channel/mode/type identifier
        size_t arg_end{0};
    };

    struct CharRange {
        char32_t first{0};
        char32_t last{0};
    };

    enum class AtomQuantifier : unsigned char {
        once = 0, // no suffix
        optional, // ?
        star,     // *
        plus      // +
    };

    struct LexerAtom {
        LexerAtomKind kind{};
        AtomQuantifier quantifier{AtomQuantifier::once};
        uint16_t paren_depth{0};
        uint16_t match_index{0}; // For lparen <-> rparen O(1) jump
        size_t start{0};
        size_t end{0};
        bool negated{false};
        bool non_greedy{false};
        cairns::fixed_stack<CharRange, 32> char_ranges{}; // Populated when kind == LexerAtomKind::char_class
        uint16_t ref_rule_index{0xFFFF};
    };

    template <typename TokenKind, size_t MaxAtomsPerRule = 64>
    struct CompiledLexerRule {
        TokenKind token{};
        size_t name_start{0};
        size_t name_end{0};
        bool is_fragment{false};
        bool is_skip{false};
        bool is_hidden{false};
        cairns::fixed_stack<LexerAtom, MaxAtomsPerRule> atoms{};
        cairns::fixed_stack<LexerCommand, 4> commands{};
    };

    constexpr bool same_identifier(std::string_view id, std::u8string_view u8_name) noexcept {
        if (id.size() != u8_name.size()) return false;
        for (size_t i = 0; i < id.size(); ++i) {
            if (static_cast<char8_t>(id[i]) != u8_name[i]) return false;
        }
        return true;
    };

    template <typename TokenKind>
    consteval TokenKind bind_token_kind(std::u8string_view rule_name) {
        template for (constexpr auto e : std::define_static_array(std::meta::enumerators_of(^^TokenKind))) {
            if (same_identifier(std::meta::identifier_of(e), rule_name)) {
                return [:e:];
            }
        }
        return TokenKind{}; // Fallback / EOF / Unknown enumerator
    };

    constexpr char32_t decode_escape(std::u8string_view sv, size_t& i) noexcept {
        if (i >= sv.size()) return 0;
        char8_t c = sv[i++];
        switch (c) {
            case u8'n': return U'\n';
            case u8'r': return U'\r';
            case u8't': return U'\t';
            case u8'b': return U'\b';
            case u8'f': return U'\f';
            case u8'\\': return U'\\';
            case u8'-': return U'-';
            case u8']': return U']';
            case u8'[': return U'[';
            case u8'u': {
                char32_t cp = 0;
                if (i < sv.size() && sv[i] == u8'{') {
                    ++i; // \u{XXXX}
                    while (i < sv.size() && sv[i] != u8'}') {
                        char8_t h = sv[i++];
                        cp <<= 4;
                        if (h >= u8'0' && h <= u8'9') cp |= (h - u8'0');
                        else if (h >= u8'a' && h <= u8'f') cp |= (h - u8'a' + 10);
                        else if (h >= u8'A' && h <= u8'F') cp |= (h - u8'A' + 10);
                    }
                    if (i < sv.size() && sv[i] == u8'}') ++i;
                } else {
                    for (int k = 0; k < 4 && i < sv.size(); ++k) {
                        char8_t h = sv[i++];
                        cp <<= 4;
                        if (h >= u8'0' && h <= u8'9') cp |= (h - u8'0');
                        else if (h >= u8'a' && h <= u8'f') cp |= (h - u8'a' + 10);
                        else if (h >= u8'A' && h <= u8'F') cp |= (h - u8'A' + 10);
                    }
                }
                return cp;
            }
            default: return static_cast<char32_t>(c);
        }
    };

    constexpr char32_t decode_utf8_char(std::u8string_view sv, size_t& i) noexcept {
        if (i >= sv.size()) return 0;
        if (sv[i] == u8'\\') {
            ++i;
            return decode_escape(sv, i);
        }
        char8_t b0 = sv[i++];
        if (b0 < 0x80) return static_cast<char32_t>(b0);
        if ((b0 & 0xE0) == 0xC0 && i < sv.size()) {
            char32_t cp = (b0 & 0x1F) << 6;
            cp |= (sv[i++] & 0x3F);
            return cp;
        }
        if ((b0 & 0xF0) == 0xE0 && i + 1 < sv.size()) {
            char32_t cp = (b0 & 0x0F) << 12;
            cp |= (sv[i++] & 0x3F) << 6;
            cp |= (sv[i++] & 0x3F);
            return cp;
        }
        if ((b0 & 0xF8) == 0xF0 && i + 2 < sv.size()) {
            char32_t cp = (b0 & 0x07) << 18;
            cp |= (sv[i++] & 0x3F) << 12;
            cp |= (sv[i++] & 0x3F) << 6;
            cp |= (sv[i++] & 0x3F);
            return cp;
        }
        return static_cast<char32_t>(b0);
    }

    template <size_t MaxRanges>
    constexpr void parse_char_class_ranges(std::u8string_view inside, cairns::fixed_stack<CharRange, MaxRanges>& out) noexcept {
        size_t i = 0;
        while (i < inside.size()) {
            char32_t first = decode_utf8_char(inside, i);
            if (i + 1 < inside.size() && inside[i] == u8'-') {
                ++i; // consume '-'
                char32_t last = decode_utf8_char(inside, i);
                out.push(CharRange{first, last});
            } else {
                out.push(CharRange{first, first});
            }
        }
    };

    template <
        typename TokenKind = uint16_t,
        size_t MaxRules = 256,
        size_t MaxAtomsPerRule = 64
    >
    struct CompiledLexer {
        cairns::fixed_stack<CompiledLexerRule<TokenKind, MaxAtomsPerRule>, MaxRules> rules{};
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
        
        template <cairns::fixed_string Name>
        [[nodiscard]] consteval TokenKind token_id(std::u8string_view source) const {
            uint16_t raw_id = symbols.template id_of<Name>(source);
            if constexpr (std::is_enum_v<TokenKind>) {
                return bind_token_kind<TokenKind>(symbols.name_of(source, raw_id));
            } else {
                return static_cast<TokenKind>(raw_id);
            }
        }
    };

    template <
        typename TokenKind,
        size_t MaxRules = 256,
        size_t MaxAtomsPerRule = 64
    >
    struct lexer_emitter {
        using VertexTuple = std::tuple<size_t, sylvanmats::metaphrase::g4_marker>;
        using EdgeTuple   = std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>;

        std::u8string_view source{};
        std::span<const VertexTuple> vertices{};
        CompiledLexer<TokenKind, MaxRules, MaxAtomsPerRule> out{};
        cairns::fixed_stack<uint16_t, 32> paren_stack{};

        bool in_rule_rhs{false};
        bool next_negated{false};
        size_t current_rule_vertex{0};

        bool in_lexer_command{false};
        bool expecting_command_arg{false};
        
        [[nodiscard]] constexpr std::u8string_view slice(const sylvanmats::metaphrase::g4_marker& m) const noexcept {
            if (m.end >= m.start && m.end <= source.size()) {
                return source.substr(m.start, m.end - m.start);
            }
            return {};
        }

        constexpr void on_enter(size_t u, const VertexTuple& v_data, size_t /*child_count*/) noexcept {
            using namespace sylvanmats::metaphrase;
            const auto& marker = std::get<1>(v_data);

            switch (marker.marker) {
                case CAIRN_MARKER_LEXER_RULE: {
                    CompiledLexerRule<TokenKind, MaxAtomsPerRule> rule{};
                    rule.name_start  = marker.start;
                    rule.name_end    = marker.end;
                    rule.is_fragment = marker.fragment;

                    if (!rule.is_fragment) {
                        uint16_t sym_id = out.symbols.intern(source, marker.start, marker.end);
                        if constexpr (std::is_enum_v<TokenKind>) {
                            rule.token = bind_token_kind<TokenKind>(slice(marker));
                        } else {
                            rule.token = static_cast<TokenKind>(sym_id);
                        }
                    }

                    out.rules.push(rule);
                    current_rule_vertex   = u;
                    in_rule_rhs           = false;
                    in_lexer_command      = false;
                    expecting_command_arg = false;
                    next_negated          = false;
                    while (!paren_stack.empty()) paren_stack.pop();
                    break;
                }
                case CAIRN_MARKER_COLON: {
                    if (!out.rules.empty()) in_rule_rhs = true;
                    break;
                }
                case CAIRN_MARKER_ARROW: {
                    if (in_rule_rhs) {
                        in_lexer_command      = true;
                        expecting_command_arg = false;
                    }
                    break;
                }
                case CAIRN_MARKER_SKIP: {
                    if (in_rule_rhs && !out.rules.empty()) {
                        out.rules.back().is_skip = true;
                        out.rules.back().commands.push(LexerCommand{.kind = LexerCommandKind::skip});
                    }
                    break;
                }
                case CAIRN_MARKER_RPARENTHESE: { // '('
                    if (in_rule_rhs && !in_lexer_command && !out.rules.empty()) {
                        auto& atoms = out.rules.back().atoms;
                        uint16_t open_idx = static_cast<uint16_t>(atoms.size());
                        atoms.push(LexerAtom{
                            .kind        = LexerAtomKind::lparen,
                            .paren_depth = static_cast<uint16_t>(paren_stack.size() + 1),
                            .start       = marker.start,
                            .end         = marker.end,
                            .negated     = next_negated
                        });
                        paren_stack.push(open_idx);
                        next_negated = false;
                    }
                    break;
                }
                case CAIRN_MARKER_LPARENTHESE: { // ')'
                    if (in_rule_rhs && !in_lexer_command && !out.rules.empty() && !paren_stack.empty()) {
                        auto& atoms = out.rules.back().atoms;
                        uint16_t open_idx  = paren_stack.back();
                        paren_stack.pop();
                        uint16_t close_idx = static_cast<uint16_t>(atoms.size());

                        atoms[open_idx].match_index = close_idx;
                        atoms.push(LexerAtom{
                            .kind        = LexerAtomKind::rparen,
                            .paren_depth = static_cast<uint16_t>(paren_stack.size() + 1),
                            .match_index = open_idx,
                            .start       = marker.start,
                            .end         = marker.end
                        });
                    }
                    break;
                }
                case CAIRN_MARKER_RBRACKET: {
                    if (in_rule_rhs && !in_lexer_command && !out.rules.empty()) {
                        std::u8string_view inside = slice(marker);
                        bool bracket_negated = next_negated;
                        if (!inside.empty() && inside[0] == u8'^') {
                            bracket_negated = !bracket_negated;
                            inside.remove_prefix(1);
                        }
                        LexerAtom atom{
                            .kind    = LexerAtomKind::char_class,
                            .start   = marker.start,
                            .end     = marker.end,
                            .negated = bracket_negated
                        };
                        parse_char_class_ranges(inside, atom.char_ranges);
                        out.rules.back().atoms.push(atom);
                        next_negated = false;
                    }
                    break;
                }
                case CAIRN_MARKER_QUESTION_MARK:
                case CAIRN_MARKER_STAR:
                case CAIRN_MARKER_PLUS: {
                    if (in_rule_rhs && !in_lexer_command && !out.rules.empty() && !out.rules.back().atoms.empty()) {
                        auto& atoms = out.rules.back().atoms;
                        auto& last  = atoms.back();

                        if (marker.marker == CAIRN_MARKER_QUESTION_MARK && last.quantifier != AtomQuantifier::once) {
                            last.non_greedy = true;
                            if (last.kind == LexerAtomKind::rparen && last.match_index < atoms.size()) {
                                atoms[last.match_index].non_greedy = true;
                            }
                        } else {
                            AtomQuantifier q = AtomQuantifier::optional;
                            if (marker.marker == CAIRN_MARKER_STAR) q = AtomQuantifier::star;
                            if (marker.marker == CAIRN_MARKER_PLUS) q = AtomQuantifier::plus;
                            last.quantifier = q;
                            if (last.kind == LexerAtomKind::rparen && last.match_index < atoms.size()) {
                                atoms[last.match_index].quantifier = q;
                            }
                        }
                    }
                    break;
                }
                case CAIRN_MARKER_ALT: {
                    if (in_rule_rhs && !in_lexer_command && !out.rules.empty()) {
                        out.rules.back().atoms.push(LexerAtom{
                            .kind        = LexerAtomKind::alt,
                            .paren_depth = static_cast<uint16_t>(paren_stack.size()),
                            .start       = marker.start,
                            .end         = marker.end
                        });
                    }
                    break;
                }
                case CAIRN_MARKER_IDENTIFIER: {
                    if (!in_rule_rhs || out.rules.empty()) break;

                    if (in_lexer_command) {
                        if (!expecting_command_arg) {
                            // Command name: pushMode, popMode, mode, channel, type, more
                            std::u8string_view cmd = slice(marker);
                            LexerCommand lc{};
                            if (cmd == u8"pushMode")      { lc.kind = LexerCommandKind::push_mode; expecting_command_arg = true; }
                            else if (cmd == u8"popMode")  { lc.kind = LexerCommandKind::pop_mode; }
                            else if (cmd == u8"mode")     { lc.kind = LexerCommandKind::mode;      expecting_command_arg = true; }
                            else if (cmd == u8"channel")  { lc.kind = LexerCommandKind::channel;   expecting_command_arg = true; }
                            else if (cmd == u8"type")     { lc.kind = LexerCommandKind::type;      expecting_command_arg = true; }
                            else if (cmd == u8"more")     { lc.kind = LexerCommandKind::more; }
                            out.rules.back().commands.push(lc);
                        } else if (!out.rules.back().commands.empty()) {
                            // Command argument inside (...), e.g., HIDDEN or STRING_MODE
                            out.rules.back().commands.back().arg_start = marker.start;
                            out.rules.back().commands.back().arg_end   = marker.end;
                            if (out.rules.back().commands.back().kind == LexerCommandKind::channel && slice(marker) == u8"HIDDEN") {
                                out.rules.back().is_hidden = true;
                            }
                            expecting_command_arg = false;
                        }
                    } else {
                        // Normal fragment/rule reference on RHS
                        out.rules.back().atoms.push(LexerAtom{
                            .kind    = LexerAtomKind::identifier_ref,
                            .start   = marker.start,
                            .end     = marker.end,
                            .negated = next_negated
                        });
                        next_negated = false;
                    }
                    break;
                }
                case CAIRN_MARKER_LITERAL: {
                    if (in_rule_rhs && !in_lexer_command && !out.rules.empty()) {
                        out.rules.back().atoms.push(LexerAtom{
                            .kind    = LexerAtomKind::literal,
                            .start   = marker.start,
                            .end     = marker.end,
                            .negated = next_negated
                        });
                        next_negated = false;
                    }
                    break;
                }
                case CAIRN_MARKER_TILDE: {
                    if (in_rule_rhs && !in_lexer_command) {
                        next_negated = true;
                    }
                    break;
                }
                case CAIRN_MARKER_DOT_DOT: {
                    if (in_rule_rhs && !in_lexer_command && !out.rules.empty()) {
                        out.rules.back().atoms.push(LexerAtom{
                            .kind        = LexerAtomKind::range_dot_dot,
                            .paren_depth = static_cast<uint16_t>(paren_stack.size()),
                            .start       = marker.start,
                            .end         = marker.end
                        });
                    }
                    break;
                }
                case CAIRN_MARKER_COMMA: {
                    if (in_lexer_command) {
                        expecting_command_arg = false; // Ready for next chained command
                    }
                    break;
                }
                case CAIRN_MARKER_SEMICOLON: {
                    in_rule_rhs           = false;
                    in_lexer_command      = false;
                    expecting_command_arg = false;
                    next_negated          = false;
                    break;
                }
                default:
                    // LITERAL, TILDE, ALT, STAR, PLUS, QUESTION_MARK, DOT_DOT handled here as before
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
                // Prune comments and parser rules when generating lexer tables
                if (kind == CAIRN_MARKER_LINE_COMMENT ||
                    kind == CAIRN_MARKER_MULTILINE_COMMENT ||
                    kind == CAIRN_MARKER_PARSER_RULE) {
                    return cairns::dfs_control::prune_branch;
                }
            }
            return cairns::dfs_control::continue_dfs;
        }

        constexpr void on_exit(size_t u, const VertexTuple& v_data, size_t /*child_count*/) noexcept {
            if (u == current_rule_vertex && in_rule_rhs) {
                in_rule_rhs = false;
                next_negated = false;
                using namespace sylvanmats::metaphrase;
                const auto& marker = std::get<1>(v_data);

                // switch (marker.marker) {
                // }
            }
        }
    };

    template <typename Rules>
    constexpr void link_lexer_rules(Rules& rules, std::u8string_view source) noexcept {
        for (size_t i = 0; i < rules.size(); ++i) {
            auto& atoms = rules[i].atoms;

            // Pass 1: Fold [literal, range_dot_dot, literal] -> char_class and resolve identifier_ref
            size_t write_idx = 0;
            for (size_t read_idx = 0; read_idx < atoms.size(); ++read_idx) {
                if (atoms[read_idx].kind == LexerAtomKind::literal &&
                    read_idx + 2 < atoms.size() &&
                    atoms[read_idx + 1].kind == LexerAtomKind::range_dot_dot &&
                    atoms[read_idx + 2].kind == LexerAtomKind::literal) {

                    size_t i0 = 0;
                    size_t i1 = 0;
                    char32_t first = decode_utf8_char(
                        source.substr(atoms[read_idx].start, atoms[read_idx].end - atoms[read_idx].start), i0);
                    char32_t last = decode_utf8_char(
                        source.substr(atoms[read_idx + 2].start, atoms[read_idx + 2].end - atoms[read_idx + 2].start), i1);

                    LexerAtom folded = atoms[read_idx];
                    folded.kind = LexerAtomKind::char_class;
                    folded.end  = atoms[read_idx + 2].end;
                    folded.quantifier = atoms[read_idx + 2].quantifier;
                    folded.char_ranges.push(CharRange{first, last});

                    atoms[write_idx++] = folded;
                    read_idx += 2; // Skip '..' and upper bound literal
                    continue;
                }

                LexerAtom current = atoms[read_idx];
                if (current.kind == LexerAtomKind::identifier_ref) {
                    std::u8string_view target = source.substr(current.start, current.end - current.start);
                    for (size_t r = 0; r < rules.size(); ++r) {
                        std::u8string_view rname = source.substr(rules[r].name_start, rules[r].name_end - rules[r].name_start);
                        if (rname == target) {
                            current.ref_rule_index = static_cast<uint16_t>(r);
                            break;
                        }
                    }
                }
                atoms[write_idx++] = current;
            }

            while (atoms.size() > write_idx) {
                atoms.pop();
            }

            // Pass 2: Re-link lparen <-> rparen match_index after compaction
            cairns::fixed_stack<uint16_t, 32> paren_stack{};
            for (uint16_t idx = 0; idx < static_cast<uint16_t>(atoms.size()); ++idx) {
                if (atoms[idx].kind == LexerAtomKind::lparen) {
                    paren_stack.push(idx);
                } else if (atoms[idx].kind == LexerAtomKind::rparen && !paren_stack.empty()) {
                    uint16_t open_idx = paren_stack.back();
                    paren_stack.pop();
                    atoms[open_idx].match_index = idx;
                    atoms[idx].match_index      = open_idx;
                }
            }
        }
    }

    template <typename TokenKind = uint16_t, size_t MaxRules = 256, size_t MaxAtomsPerRule = 64>
    class LexerGenerator {
    public:
        template <size_t N, typename ASTTuple>
        static consteval auto generate(const char8_t (&source)[N], const ASTTuple& ast) noexcept {
            const size_t len = (N > 0 && source[N - 1] == u8'\0') ? (N - 1) : N;
            return generate(std::u8string_view{source, len}, ast);
        }

        template <typename ASTTuple>
        static consteval auto generate(std::u8string_view source, const ASTTuple& ast) noexcept {
            const auto& vertices = std::get<0>(ast);
            const auto& edges    = std::get<1>(ast);

            lexer_emitter<TokenKind, MaxRules, MaxAtomsPerRule> emitter{
                .source   = source,
                .vertices = std::span{vertices.data(), vertices.size()}
            };
            cairns::dfs(vertices, edges, emitter, 0);
            link_lexer_rules(emitter.out.rules, source);
            return emitter.out;
        }
    };

}


#pragma once

#include <string_view>
#include <tuple>

#include "cairns/fixed_stack.h"
#include "cairns/graph_printer.h"

namespace sylvanmats{
    namespace metaphrase{
    enum CAIRN_MARKER {
        CAIRN_MARKER_ROOT,
        CAIRN_MARKER_LEXER_RULE,
        CAIRN_MARKER_LEXER_TOKEN,
        CAIRN_MARKER_PARSER_RULE,
        CAIRN_MARKER_PARSER_TOKEN,
        CAIRN_MARKER_PARSER_TOKEN_ALT,
        CAIRN_MARKER_PARSER_TOKEN_SEQ,
        CAIRN_MARKER_PARSER_TOKEN_REPEAT,
        CAIRN_MARKER_PARSER_TOKEN_OPTIONAL,
        CAIRN_MARKER_PARSER_TOKEN_NOT,
        CAIRN_MARKER_PARSER_RULE_ALT,
        CAIRN_MARKER_PARSER_RULE_SEQ,
        CAIRN_MARKER_PARSER_RULE_REPEAT,
        CAIRN_MARKER_PARSER_RULE_OPTIONAL,
        CAIRN_MARKER_PARSER_RULE_NOT,
        CAIRN_MARKER_TOKEN,
        CAIRN_MARKER_TOKEN_ALT,
        CAIRN_MARKER_TOKEN_SEQ,
        CAIRN_MARKER_TOKEN_REPEAT,
        CAIRN_MARKER_TOKEN_OPTIONAL,
        CAIRN_MARKER_TOKEN_NOT,
        CAIRN_MARKER_RULE_ALT,
        CAIRN_MARKER_RULE_SEQ,
        CAIRN_MARKER_RULE_REPEAT,
        CAIRN_MARKER_RULE_OPTIONAL,
        CAIRN_MARKER_RULE_NOT,
        CAIRN_MARKER_PREDICATE,
        CAIRN_MARKER_PREDICATE_ALT,
        CAIRN_MARKER_PREDICATE_SEQ,
        CAIRN_MARKER_PREDICATE_REPEAT,
        CAIRN_MARKER_PREDICATE_OPTIONAL,
        CAIRN_MARKER_PREDICATE_NOT,
        CAIRN_MARKER_ACTION,
        CAIRN_MARKER_ACTION_ALT,
        CAIRN_MARKER_ACTION_SEQ,
        CAIRN_MARKER_ACTION_REPEAT,
        CAIRN_MARKER_ACTION_OPTIONAL,
        CAIRN_MARKER_ACTION_NOT,
        CAIRN_MARKER_PREDICATE_ACTION,
        CAIRN_MARKER_PREDICATE_ACTION_ALT,
        CAIRN_MARKER_PREDICATE_ACTION_SEQ,
        CAIRN_MARKER_PREDICATE_ACTION_REPEAT,
        CAIRN_MARKER_PREDICATE_ACTION_OPTIONAL,
        CAIRN_MARKER_PREDICATE_ACTION_NOT,
        CAIRN_MARKER_ACTION_PREDICATE,
        CAIRN_MARKER_ACTION_PREDICATE_ALT,
        CAIRN_MARKER_ACTION_PREDICATE_SEQ,
        CAIRN_MARKER_ACTION_PREDICATE_REPEAT,
        CAIRN_MARKER_ACTION_PREDICATE_OPTIONAL,
        CAIRN_MARKER_ACTION_PREDICATE_NOT,
        CAIRN_MARKER_MODE,
        CAIRN_MARKER_MODE_ALT,
        CAIRN_MARKER_MODE_SEQ,
        CAIRN_MARKER_MODE_REPEAT,
        CAIRN_MARKER_MODE_OPTIONAL,
        CAIRN_MARKER_MODE_NOT,
        CAIRN_MARKER_MODE_PREDICATE,
        CAIRN_MARKER_MODE_ACTION,
        CAIRN_MARKER_MODE_PREDICATE_ALT,
        CAIRN_MARKER_MODE_PREDICATE_SEQ,
        CAIRN_MARKER_MODE_PREDICATE_REPEAT,
        CAIRN_MARKER_MODE_PREDICATE_OPTIONAL,
        CAIRN_MARKER_MODE_PREDICATE_NOT,
        CAIRN_MARKER_MODE_ACTION_ALT,
        CAIRN_MARKER_MODE_ACTION_SEQ,
        CAIRN_MARKER_MODE_ACTION_REPEAT,
        CAIRN_MARKER_MODE_ACTION_OPTIONAL,
        CAIRN_MARKER_MODE_ACTION_NOT,
        CAIRN_MARKER_MULTILINE_COMMENT,
        CAIRN_MARKER_LINE_COMMENT,
        CAIRN_MARKER_LEXER,
        CAIRN_MARKER_PARSER,
        CAIRN_MARKER_GRAMMAR,
        CAIRN_MARKER_OPTIONS,
        CAIRN_MARKER_TOKENS,
        CAIRN_MARKER_IMPORT,
        CAIRN_MARKER_CHANNELS,
        CAIRN_MARKER_FRAGMENT,
        CAIRN_MARKER_SKIP,
        CAIRN_MARKER_IDENTIFIER,
        CAIRN_MARKER_EQ,
        CAIRN_MARKER_SEMICOLON,
        CAIRN_MARKER_COLON,
        CAIRN_MARKER_COMMA,
        CAIRN_MARKER_ALT,
        CAIRN_MARKER_PLUS,
        CAIRN_MARKER_STAR,
        CAIRN_MARKER_QUESTION_MARK,
        CAIRN_MARKER_DASH,
        CAIRN_MARKER_POUND,
        CAIRN_MARKER_TILDE,
        CAIRN_MARKER_ARROW,
        CAIRN_MARKER_DOT_DOT,
        CAIRN_MARKER_END,
        CAIRN_MARKER_RBRACE,
        CAIRN_MARKER_LBRACE,
        CAIRN_MARKER_RPARENTHESE,
        CAIRN_MARKER_LPARENTHESE,
        CAIRN_MARKER_RBRACKET,
        CAIRN_MARKER_LBRACKET,
        CAIRN_MARKER_LITERAL
    };

    enum EDGE_KIND{
        EDGE_EQ
    };

    enum MODE_CONTEXT{
        MODE_DEFAULT
    };

    struct g4_marker{
        CAIRN_MARKER marker=CAIRN_MARKER_END;
        [[=cairns::skip_print{}]] size_t parent=0;
        size_t start=0;
        size_t end=0;
        bool fragment{false};
    };

    }
    namespace antlr4::parse{

    inline constexpr char8_t g4LexerBuffer[] ={
#embed "ANTLRv4Lexer.g4"
        };

    inline constexpr char8_t g4ParserBuffer[] ={
#embed "ANTLRv4Parser.g4"
        };

    using LexerType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4LexerBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4LexerBuffer)>>;
    using ParserType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4ParserBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4ParserBuffer)>>;

    }
}
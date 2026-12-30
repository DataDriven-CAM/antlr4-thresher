#pragma once

#include <string_view>
#include <tuple>

#include "cairns/fixed_stack.h"
#include "cairns/graph_printer.h"

#include "metaphrase/SchemaType.h"
namespace sylvanmats::antlr4::parse{

    inline constexpr char8_t g4LexerBuffer[] ={
#embed "ANTLRv4Lexer.g4"
        };

    inline constexpr char8_t g4ParserBuffer[] ={
#embed "ANTLRv4Parser.g4"
        };

    using LexerType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4LexerBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4LexerBuffer)>>;
    using ParserType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4ParserBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4ParserBuffer)>>;

}

#define DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING
#include <doctest/doctest.h>
#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <locale>
#include <codecvt>
#include <format>

#define protected public
#define private public
#include "publishing/formatting.h"

#include "parse/G4Reader.h"

TEST_SUITE ("metaphrase"){
    
TEST_CASE("test g4 metaphrase as gbnf"){
    REQUIRE(sylvanmats::antlr4::parse::globalLexerAST != nullptr);
    REQUIRE(sylvanmats::antlr4::parse::globalParserAST != nullptr);
    REQUIRE(!sylvanmats::antlr4::parse::globalASTGraph.empty());
    REQUIRE(!sylvanmats::antlr4::parse::globalLexerGbnf.empty());

    CHECK_EQ(std::get<0>(*sylvanmats::antlr4::parse::globalLexerAST).size(), 86007);
    CHECK_EQ(std::get<1>(*sylvanmats::antlr4::parse::globalLexerAST).size(), 86006);
    REQUIRE(sizeof(sylvanmats::antlr4::parse::g4LexerBuffer)>2);
    CHECK_EQ(std::get<0>(*sylvanmats::antlr4::parse::globalParserAST).size(), 86007);
    CHECK_EQ(std::get<1>(*sylvanmats::antlr4::parse::globalParserAST).size(), 86006);
    REQUIRE(sizeof(sylvanmats::antlr4::parse::g4ParserBuffer)>2);
     std::cout << sylvanmats::antlr4::parse::globalASTGraph<<std::endl;
     std::cout << sylvanmats::antlr4::parse::globalLexerGbnf<<std::endl;
}

TEST_CASE("test g4 metaphrase to lexer"){
    constexpr char8_t jsonBuffer[] ={
#embed "XPath31Lexer.g4"
    };

}

}
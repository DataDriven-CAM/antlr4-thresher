#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#define DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING
#include <doctest/doctest.h>

#include <contracts>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <string_view>
#include <locale>
#include <codecvt>
#include <cstring>
#include <cwchar>
#include <sstream>
#include <regex>
#include <iterator>
#include <numbers>
#include <cassert>
#include <ranges>
#include <chrono>
#include <algorithm>
#include <valarray>
#include <limits>
#include <meta>

#define FMT_HEADER_ONLY
#include "graph/container/compressed_graph.hpp"

#define protected public
#include "parse/G4Reader.h"
#include "dsl/Morpher.h"
#include "primeval/LexerGenerator.h"
#include "primeval/LexerStream.h"
#include "primeval/ParserGenerator.h"

#include "graph/views/dfs.hpp"

#include "mio/mmap.hpp"

void handle_contract_violation(const std::contracts::contract_violation& violation) noexcept {
    std::fprintf(
        stderr,
        "Contract violation in %s:%u: %s\n",
        violation.location().file_name(),
        violation.location().line(),
        violation.comment()
    );
    std::abort();
}

constexpr std::u8string_view rule_name_view(
    std::u8string_view src,
    size_t start,
    size_t end
) noexcept {
    return src.substr(start, end - start);
}

template <typename Rules>
constexpr const auto* find_compiled_rule(
    const Rules& rules,
    std::u8string_view src,
    std::u8string_view target
) noexcept {
    for (size_t i = 0; i < rules.size(); ++i) {
        if (rule_name_view(src, rules[i].name_start, rules[i].name_end) == target) {
            return &rules[i];
        }
    }
    return static_cast<const std::remove_cvref_t<decltype(rules[0])>*>(nullptr);
}

TEST_SUITE ("grammars"){

TEST_CASE("test u16 fmt formatting"){
    /*std::u16string h=u"Hello";
    std::u16string w=u"world";
    std::u16string s=u"something";
    std::u16string fs=u"{} {}!";
    std::u16string hw=std::format(fs, h, w, s);
    CHECK_EQ(hw, u"Hello world!");*/
    //std::vector<std::string> tokens={"DOUBLE", "MINUS", "PLUS", "DIGIT"};
    std::vector<std::wstring> tokens={L"DOUBLE", L"MINUS", L"PLUS", L"DIGIT"};
    //std::arg("tokens", tokens);
    std::wstring content=fmt::format(L" {}\n", tokens);
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>, wchar_t> cv;
    std::wstring contentResults=L" [\"DOUBLE\", \"MINUS\", \"PLUS\", \"DIGIT\"]\n";
    CHECK(content.compare(contentResults)==0);
    CHECK_EQ(content, contentResults);
}

TEST_CASE("test graph-v3"){
    std::string content=R"(lexer grammar NLPLexer;
tokens { STRING }
)";
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
    std::u16string utf16 = utf16conv.from_bytes(content);
    std::u16string::const_iterator it = utf16.begin();
    std::vector<sylvanmats::antlr4::parse::ast_node> vertices;
    vertices.push_back(sylvanmats::antlr4::parse::ast_node{.start=&(*it), .stop=&(*it)+4, .token_start=sylvanmats::antlr4::parse::STRING_LITERAL});
    vertices.push_back(sylvanmats::antlr4::parse::ast_node{.start=&(*it)+6, .stop=&(*it)+12, .token_start=sylvanmats::antlr4::parse::STRING_LITERAL});
    vertices.push_back(sylvanmats::antlr4::parse::ast_node{.start=&(*it)+14, .stop=&(*it)+21, .token_start=sylvanmats::antlr4::parse::STRING_LITERAL});
    graph::container::compressed_graph<int, sylvanmats::antlr4::parse::ast_node> astGraph{{0,1,1}, {1,2,1}};
    //astGraph.reserve(3);
    astGraph.load_vertices(vertices, [&vertices](const sylvanmats::antlr4::parse::ast_node& nm) ->graph::copyable_vertex_t< graph::vertex_id_t<graph::container::compressed_graph<int, sylvanmats::antlr4::parse::ast_node>>, sylvanmats::antlr4::parse::ast_node>{
        auto uid = static_cast<graph::vertex_id_t<graph::container::compressed_graph<int, sylvanmats::antlr4::parse::ast_node>>>(&nm - vertices.data());
        return {uid, nm};
    });
    std::cout<<"size: "<<graph::num_vertices(astGraph)<<" "<<graph::vertices(astGraph).size()<<std::endl;
    CHECK_EQ(graph::num_vertices(astGraph), 3);
    CHECK_EQ(graph::vertices(astGraph).size(), 3);
    CHECK_EQ(graph::num_edges(astGraph), 2);
}

TEST_CASE("test small lexer"){
    auto start = std::chrono::high_resolution_clock::now();
    std::string content=R"(// just a start

lexer grammar SmallLexer;

UnsignedInteger : ( Digit )+;
PlusPlus : Plus Plus;
MinusMinus : Minus Minus;
Double : '=';
Minus : '-';
Plus : '+';
Times : '*';
Digit : '0' .. '9';
)";
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
    std::u16string utf16 = utf16conv.from_bytes(content);
    sylvanmats::antlr4::parse::G4Reader g4Reader;
    g4Reader(utf16, [](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
        std::string ns="sylvanmats::antlr4::parse";
        sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
        std::filesystem::path directory="./";
        sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
        morpher(utf16, dagGraph);
        std::string&& content=codeGenerator();
        std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
        std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
        os.close();
    });
    //g4Reader.display();
    CHECK_EQ(graph::num_vertices(g4Reader.dagGraph), 44);
    CHECK_EQ(graph::num_edges(g4Reader.dagGraph), 43);
    auto end = std::chrono::high_resolution_clock::now();
    std::cout << "elapsed time: " << std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count()*1.0e-9 << "s\n";
    content=R"(// just a start

parser grammar SmallParser;

options {
    tokenVocab = SmallLexer;
}

eq : term ((Plus|Minus) term)*;

term : mconstant Times mconstant;
mconstant : UnsignedInteger;
)";

    std::u16string utf16P = utf16conv.from_bytes(content);
    sylvanmats::antlr4::parse::G4Reader g4ReaderP;
    g4ReaderP(utf16P, [](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
        std::string ns="sylvanmats::antlr4::parse";
        sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
        std::filesystem::path directory="./";
        sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
        morpher(utf16, dagGraph);
        std::string&& content=codeGenerator();
        std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
        std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
        os.close();
    });
    //g4Reader.display();
    CHECK_EQ(graph::num_vertices(g4ReaderP.dagGraph), 32);
    CHECK_EQ(graph::num_edges(g4ReaderP.dagGraph), 30);
    auto end2 = std::chrono::high_resolution_clock::now();
    std::cout << "elapsed time: " << std::chrono::duration_cast<std::chrono::nanoseconds>(end2-end).count()*1.0e-9 << "s\n";

}

TEST_CASE("test antlr4 lex basic parse"){
    std::filesystem::path filePath="../cpp_modules/grammars-v4/antlr/antlr4/LexBasic.g4";
    std::filesystem::path directory="./";
    if(filePath.has_parent_path())
        directory=filePath.parent_path();
    const int fdAntlr = open(filePath.c_str(), O_RDONLY);
    mio::mmap_source mmapAntlr(fdAntlr, 0, mio::map_entire_file);
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
    std::u16string utf16 = utf16conv.from_bytes(mmapAntlr.begin());
    sylvanmats::antlr4::parse::G4Reader g4Reader;
    g4Reader(utf16, [&directory](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
        std::string ns="sylvanmats::antlr4::parse";
        std::filesystem::path directory="./";
        sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
        sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
        morpher(utf16, dagGraph);
        std::string&& content=codeGenerator();
        std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
        std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
        os.close();
    });
    //g4Reader.display();
    CHECK_EQ(graph::num_vertices(g4Reader.dagGraph), 370);
    CHECK_EQ(graph::num_edges(g4Reader.dagGraph), 369);
}

TEST_CASE("test antlr4 self parse"){
    std::filesystem::path filePath="../cpp_modules/grammars-v4/antlr/antlr4/ANTLRv4Lexer.g4";
    std::filesystem::path directory="./";
    if(filePath.has_parent_path())
        directory=filePath.parent_path();
    sylvanmats::antlr4::parse::G4Reader g4Reader;
    g4Reader(filePath, [&directory](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
        std::string ns="sylvanmats::antlr4::parse";
        sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
        sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
        morpher(utf16, dagGraph);
        std::string&& content=codeGenerator();
        std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
        std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
        os.close();
    });
    //g4Reader.display();
    std::filesystem::path stFilePath="../cpp_modules/grammars-v4/antlr/antlr4/ANTLRv4Parser.g4";
    sylvanmats::antlr4::parse::G4Reader g4PReader;
    g4PReader(stFilePath, [&directory](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
        std::string ns="sylvanmats::antlr4::parse";
        sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
        std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
        if(options.count(u"tokenVocab")){
            codeGenerator.setTokenVocab(utf16conv.to_bytes(options[u"tokenVocab"]));
        }
        sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
        morpher(utf16, dagGraph);
        std::string&& content=codeGenerator();
        std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
        std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
        os.close();
    });
}

TEST_CASE("test xpath 3.1"){
    static constexpr char8_t g4XPath31LexerBuffer[] ={
#embed "XPath31Lexer.g4"
        };

    static constexpr char8_t g4XPath31ParserBuffer[] ={
#embed "XPath31Parser.g4"
        };

    REQUIRE(sizeof(g4XPath31LexerBuffer)>2);
    REQUIRE(sizeof(g4XPath31ParserBuffer)>2);
    using XPath31LexerType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4XPath31LexerBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4XPath31LexerBuffer)>>;
    using XPath31ParserType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4XPath31ParserBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4XPath31ParserBuffer)>>;
    static constexpr XPath31LexerType xPath31LexerAST = sylvanmats::antlr4::parse::G4Reader::bake(g4XPath31LexerBuffer);
    static constexpr XPath31ParserType xPath31ParserAST = sylvanmats::antlr4::parse::G4Reader::bake(g4XPath31ParserBuffer);
    CHECK_EQ(std::get<0>(xPath31LexerAST).size(), 677);
    CHECK_EQ(std::get<1>(xPath31LexerAST).size(), 676);
    static constexpr cairns::fixed_string<std::max(size_t{16384}, sizeof(g4XPath31LexerBuffer) * 16)> astGraph = sylvanmats::antlr4::parse::G4Reader::print<XPath31LexerType, sizeof(g4XPath31LexerBuffer) * 16>(xPath31LexerAST);
    const std::string_view lexerView = astGraph.view();
    std::cout << lexerView<<std::endl;
    CHECK_EQ(std::get<0>(xPath31ParserAST).size(), 1156);
    CHECK_EQ(std::get<1>(xPath31ParserAST).size(), 1155);
    static constexpr cairns::fixed_string<std::max(size_t{16384}, sizeof(g4XPath31ParserBuffer) * 16)> astParserGraph = sylvanmats::antlr4::parse::G4Reader::print<XPath31ParserType, sizeof(g4XPath31ParserBuffer) * 16>(xPath31ParserAST);
    const std::string_view parserView = astParserGraph.view();
    std::cout << parserView<<std::endl;

    enum class XPath31Token {
        EOF_TOKEN = 0,
        AT, BANG, CB, CC, CEQ, COLON, COLONCOLON, COMMA, CP, CS, D, DD,
        DOLLAR, EG, EQ, GE, GG, GT, LE, LL, LT, MINUS, NE, OB, OC, OP,
        P, PLUS, POUND, PP, QM, SC, SLASH, SS, STAR,
        KW_ANCESTOR, KW_AND, KW_CHILD, KW_DESCENDANT, KW_FOR, KW_IN, KW_RETURN,
        IntegerLiteral, DecimalLiteral, DoubleLiteral, StringLiteral,
        URIQualifiedName, BracedURILiteral, NCName, Whitespace, SEMI, QName, Comment, Pragmas, Digits
    };

    static constexpr auto compiledXPath31Lexer =
    sylvanmats::primeval::LexerGenerator<XPath31Token>::generate(
        g4XPath31LexerBuffer,
        xPath31LexerAST
    );
    static_assert(compiledXPath31Lexer.rules[104].token == XPath31Token::NCName);

    constexpr std::u8string_view grammarSrc{g4XPath31LexerBuffer, sizeof(g4XPath31LexerBuffer)};
    constexpr std::u8string_view parserSrc{g4XPath31ParserBuffer, sizeof(g4XPath31ParserBuffer)};
    constexpr std::u8string_view expr = u8"//book[@price >= 12.50 and count(author) > 1]/title";

    sylvanmats::primeval::LexerStream<XPath31Token, decltype(compiledXPath31Lexer)> stream(
        compiledXPath31Lexer,
        grammarSrc,
        expr
    );

    auto t0 = stream.next(); CHECK(t0.kind == XPath31Token::SS);             CHECK(t0.text == u8"//");
    auto t1 = stream.next(); CHECK(t1.kind == XPath31Token::QName);         CHECK(t1.text == u8"book");
    auto t2 = stream.next(); CHECK(t2.kind == XPath31Token::OB);             CHECK(t2.text == u8"[");
    auto t3 = stream.next(); CHECK(t3.kind == XPath31Token::AT);             CHECK(t3.text == u8"@");
    auto t4 = stream.next(); CHECK(t4.kind == XPath31Token::QName);         CHECK(t4.text == u8"price");
    auto t5 = stream.next(); CHECK(t5.kind == XPath31Token::GE);             CHECK(t5.text == u8">=");
    auto t6 = stream.next(); CHECK(t6.kind == XPath31Token::DecimalLiteral); CHECK(t6.text == u8"12.50");
    auto t7 = stream.next(); CHECK(t7.kind == XPath31Token::KW_AND);         CHECK(t7.text == u8"and");
    auto t8 = stream.next(); CHECK(t8.kind == XPath31Token::QName);         CHECK(t8.text == u8"count");
    auto t9 = stream.next(); CHECK(t9.kind == XPath31Token::OP);             CHECK(t9.text == u8"(");
    auto t10 = stream.next(); CHECK(t10.kind == XPath31Token::QName);       CHECK(t10.text == u8"author");
    auto t11 = stream.next(); CHECK(t11.kind == XPath31Token::CP);           CHECK(t11.text == u8")");
    auto t12 = stream.next(); CHECK(t12.kind == XPath31Token::GT);           CHECK(t12.text == u8">");
    auto t13 = stream.next(); CHECK(t13.kind == XPath31Token::IntegerLiteral); CHECK(t13.text == u8"1");
    auto t14 = stream.next(); CHECK(t14.kind == XPath31Token::CB);           CHECK(t14.text == u8"]");
    auto t15 = stream.next(); CHECK(t15.kind == XPath31Token::SLASH);        CHECK(t15.text == u8"/");
    auto t16 = stream.next(); CHECK(t16.kind == XPath31Token::QName);       CHECK(t16.text == u8"title");
    auto eof = stream.next(); CHECK(eof.is_eof());

    for (const auto& tok : stream) {
        // Process tok.kind, tok.text, tok.start, tok.end
    }

    constexpr std::u8string_view lexerSrc{g4XPath31LexerBuffer, sizeof(g4XPath31LexerBuffer)};

    // // 1. Compile-time sanity checks on .rodata rule table
    // static_assert(!compiledXPath31Lexer.empty());
    // static_assert(compiledXPath31Lexer.size() > 80); // XPath 3.1 has ~100+ lexer/fragment rules

    // std::cout<<"xPath31LexerAST size "<<std::get<0>(xPath31LexerAST).size()<<" max_size() / capacity() "<<(compiledXPath31Lexer.max_size() / compiledXPath31Lexer.capacity())<<std::endl;
    // constexpr auto* digitsRule = find_compiled_rule(compiledXPath31Lexer, lexerSrc, u8"Digits");
    // // static_assert(digitsRule != nullptr);
    // // static_assert(digitsRule->is_fragment);
    // // static_assert(!digitsRule->atoms.empty());

    // constexpr auto* wsRule = find_compiled_rule(compiledXPath31Lexer, lexerSrc, u8"Whitespace");
    // // static_assert(wsRule != nullptr);
    // // static_assert(wsRule->is_skip);

    // // 2. Runtime doctest assertions & diagnostic dump
    // CHECK(digitsRule->atoms[0].kind == sylvanmats::primeval::LexerAtomKind::char_class);
    // REQUIRE(!digitsRule->atoms[0].char_ranges.empty());
    // CHECK(digitsRule->atoms[0].char_ranges[0].first == U'0');
    // CHECK(digitsRule->atoms[0].char_ranges[0].last == U'9');

    // // Optional: print summary of compiled rules, char ranges, and commands
    // for (size_t i = 0; i < compiledXPath31Lexer.size(); ++i) {
    //     const auto& r = compiledXPath31Lexer[i];
    //     auto name = rule_name_view(lexerSrc, r.name_start, r.name_end);
    //     std::string_view sv(reinterpret_cast<const char*>(name.data()), name.size());
    //     MESSAGE("Rule[", i, "]: ", sv,
    //             " (fragment=", r.is_fragment,
    //             ", skip=", r.is_skip,
    //             ", atoms=", r.atoms.size(),
    //             ", cmds=", r.commands.size(), ")");

    //     for (size_t a = 0; a < r.atoms.size(); ++a) {
    //         if (r.atoms[a].kind == sylvanmats::primeval::LexerAtomKind::char_class) {
    //             for (size_t c = 0; c < r.atoms[a].char_ranges.size(); ++c) {
    //                 const auto& rng = r.atoms[a].char_ranges[c];
    //                 MESSAGE("  CharRange: U+", std::hex, static_cast<uint32_t>(rng.first),
    //                         " .. U+", static_cast<uint32_t>(rng.last), std::dec);
    //             }
    //         }
    //     }
    // }

static_assert(!compiledXPath31Lexer.rules.empty());
MESSAGE("Total compiled rules: ", compiledXPath31Lexer.rules.size());

// for (size_t i = 0; i < compiledXPath31Lexer.size(); ++i) {
//     const auto& r = compiledXPath31Lexer[i];
//     auto name = rule_name_view(lexerSrc, r.name_start, r.name_end);
//     std::string_view sv(reinterpret_cast<const char*>(name.data()), name.size());
//     std::cout << "Rule[" << i << "]: " << sv
//               << " (fragment=" << r.is_fragment
//               << ", skip=" << r.is_skip
//               << ", atoms=" << r.atoms.size()
//               << ", cmds=" << r.commands.size() << ")\n";
// }
// const auto& verts = std::get<0>(xPath31LexerAST);
// std::cout << "Total vertices: " << verts.size() << "\n";
// for (size_t i = verts.size() > 390 ? verts.size() - 430 : 0; i < verts.size(); ++i) {
//     const auto& m = std::get<1>(verts[i]);
//     auto sv = lexerSrc.substr(m.start, std::min(m.end - m.start, size_t{30}));
//     std::cout << "V[" << i << "] marker=" << static_cast<int>(m.marker)
//               << " parent=" << m.parent
//               << " text='" << std::string_view(reinterpret_cast<const char*>(sv.data()), sv.size()) << "'\n";
// }

// // Compile-time checked IDs directly from grammar rule names:
// static constexpr uint16_t TOK_QNAME = compiledXPath31Lexer.token_id<"QName">(grammarSrc);
// static constexpr uint16_t TOK_SS    = compiledXPath31Lexer.token_id<"SS">(grammarSrc);

// sylvanmats::primeval::LexerStream stream(compiledXPath31Lexer, grammarSrc, expr);
// auto t0 = stream.next();
// CHECK(t0.kind == TOK_SS);

//     std::filesystem::path filePath="../cpp_modules/grammars-v4/xpath/xpath31/XPath31Lexer.g4";
//     std::filesystem::path directory="./";
//     if(filePath.has_parent_path())
//         directory=filePath.parent_path();
//     sylvanmats::antlr4::parse::G4Reader g4Reader;
//     g4Reader(filePath, [&directory](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
//         std::string ns="sylvanmats::antlr4::parse";
//         sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
//         sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
//         morpher(utf16, dagGraph);
//         std::string&& content=codeGenerator();
//         std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
//         std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
//         os.close();
//    });
//     // std::cout<<"xpath31 parser"<<std::endl;
//     std::filesystem::path stFilePath="../cpp_modules/grammars-v4/xpath/xpath31/XPath31Parser.g4";
//     sylvanmats::antlr4::parse::G4Reader g4PReader;
//     g4PReader(stFilePath, [&directory](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
//         std::string ns="sylvanmats::antlr4::parse";
//         sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
//         std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
//         if(options.count(u"tokenVocab")){
//             // std::cout<<"xpath31 "<<utf16conv.to_bytes(options[u"tokenVocab"])<<" "<<codeGenerator.getParserClass()<<std::endl;
//             codeGenerator.setTokenVocab(utf16conv.to_bytes(options[u"tokenVocab"]));
//         }
//         sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
//         morpher(utf16, dagGraph);
//         std::string&& content=codeGenerator();
//         std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
//         std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
//         os.close();
//     });
    static constexpr auto compiledXPath31Parser =
        sylvanmats::primeval::ParserGenerator<>::generate(
            g4XPath31ParserBuffer,
            xPath31ParserAST,
            g4XPath31LexerBuffer,
            compiledXPath31Lexer
        );

    static constexpr uint16_t RULE_XPATH = compiledXPath31Parser.rule_id<"xpath">(parserSrc);
}

TEST_CASE("XPath31 zero-enum LexerGenerator and LexerStream range iteration") {
    static constexpr char8_t g4LexerBuf[] = {
        #embed "XPath31Lexer.g4"
    };
    static constexpr auto lexerAST = sylvanmats::antlr4::parse::G4Reader::bake(g4LexerBuf);

    // Default template parameter: TokenKind = uint16_t (no enum class required)
    static constexpr auto compiledLexer =
        sylvanmats::primeval::LexerGenerator<>::generate(g4LexerBuf, lexerAST);

    constexpr std::u8string_view grammarSrc{g4LexerBuf, sizeof(g4LexerBuf)};

    // Compile-time symbol ID lookups directly from .g4 rule names
    static constexpr uint16_t TOK_SS      = compiledLexer.token_id<"SS">(grammarSrc);
    static constexpr uint16_t TOK_QNAME   = compiledLexer.token_id<"QName">(grammarSrc);
    static constexpr uint16_t TOK_OB      = compiledLexer.token_id<"OB">(grammarSrc);
    static constexpr uint16_t TOK_AT      = compiledLexer.token_id<"AT">(grammarSrc);
    static constexpr uint16_t TOK_GE      = compiledLexer.token_id<"GE">(grammarSrc);
    static constexpr uint16_t TOK_DECIMAL = compiledLexer.token_id<"DecimalLiteral">(grammarSrc);
    static constexpr uint16_t TOK_CB      = compiledLexer.token_id<"CB">(grammarSrc);

    static_assert(TOK_SS != 0);
    static_assert(TOK_QNAME != 0);
    static_assert(TOK_QNAME != TOK_SS);

    constexpr std::u8string_view expr = u8"//book[@price >= 12.50]";
    sylvanmats::primeval::LexerStream stream(compiledLexer, grammarSrc, expr);

    static_assert(std::input_iterator<decltype(stream)::iterator>);
    static_assert(std::ranges::input_range<decltype(stream)>);

    cairns::fixed_stack<uint16_t, 16> kinds{};
    cairns::fixed_stack<std::u8string_view, 16> texts{};

    for (const auto& tok : stream) {
        kinds.push(tok.kind);
        texts.push(tok.text);
    }

    REQUIRE(kinds.size() == 8);
    CHECK(kinds[0] == TOK_SS);      CHECK(texts[0] == u8"//");
    CHECK(kinds[1] == TOK_QNAME);   CHECK(texts[1] == u8"book");
    CHECK(kinds[2] == TOK_OB);      CHECK(texts[2] == u8"[");
    CHECK(kinds[3] == TOK_AT);      CHECK(texts[3] == u8"@");
    CHECK(kinds[4] == TOK_QNAME);   CHECK(texts[4] == u8"price");
    CHECK(kinds[5] == TOK_GE);      CHECK(texts[5] == u8">=");
    CHECK(kinds[6] == TOK_DECIMAL); CHECK(texts[6] == u8"12.50");
    CHECK(kinds[7] == TOK_CB);      CHECK(texts[7] == u8"]");
    
}

TEST_CASE("XPath31 lexical edge cases") {
    static constexpr char8_t g4LexerBuf[] = {
        #embed "XPath31Lexer.g4"
    };
    static constexpr auto lexerAST = sylvanmats::antlr4::parse::G4Reader::bake(g4LexerBuf);
    static constexpr auto compiledLexer =
        sylvanmats::primeval::LexerGenerator<>::generate(g4LexerBuf, lexerAST);

    constexpr std::u8string_view grammarSrc{g4LexerBuf, sizeof(g4LexerBuf)};

    static constexpr uint16_t TOK_QNAME   = compiledLexer.token_id<"QName">(grammarSrc);
    static constexpr uint16_t TOK_DOUBLE  = compiledLexer.token_id<"DoubleLiteral">(grammarSrc);
    static constexpr uint16_t TOK_STRING  = compiledLexer.token_id<"StringLiteral">(grammarSrc);
    static constexpr uint16_t TOK_URI_QN  = compiledLexer.token_id<"URIQualifiedName">(grammarSrc);
    static constexpr uint16_t TOK_COMMA   = compiledLexer.token_id<"COMMA">(grammarSrc);
    static constexpr uint16_t TOK_PLUS    = compiledLexer.token_id<"PLUS">(grammarSrc);

    SUBCASE("Prefixed QName, scientific DoubleLiterals, escaped StringLiterals, and URIQualifiedName") {
        constexpr std::u8string_view expr =
            u8R"(xs:integer, 1.5e-3 + .5E+2, 'it''s', "a""b", Q{http://example.com}elem)";

        sylvanmats::primeval::LexerStream stream(compiledLexer, grammarSrc, expr);

        auto t0 = stream.next(); CHECK(t0.kind == TOK_QNAME);  CHECK(t0.text == u8"xs:integer");
        auto t1 = stream.next(); CHECK(t1.kind == TOK_COMMA);  CHECK(t1.text == u8",");
        auto t2 = stream.next(); CHECK(t2.kind == TOK_DOUBLE); CHECK(t2.text == u8"1.5e-3");
        auto t3 = stream.next(); CHECK(t3.kind == TOK_PLUS);   CHECK(t3.text == u8"+");
        auto t4 = stream.next(); CHECK(t4.kind == TOK_DOUBLE); CHECK(t4.text == u8".5E+2");
        auto t5 = stream.next(); CHECK(t5.kind == TOK_COMMA);  CHECK(t5.text == u8",");
        auto t6 = stream.next(); CHECK(t6.kind == TOK_STRING); CHECK(t6.text == u8"'it''s'");
        auto t7 = stream.next(); CHECK(t7.kind == TOK_COMMA);  CHECK(t7.text == u8",");
        auto t8 = stream.next(); CHECK(t8.kind == TOK_STRING); CHECK(t8.text == u8R"("a""b")");
        auto t9 = stream.next(); CHECK(t9.kind == TOK_COMMA);  CHECK(t9.text == u8",");
        auto t10 = stream.next(); CHECK(t10.kind == TOK_URI_QN); CHECK(t10.text == u8"Q{http://example.com}elem");
        CHECK(stream.next().is_eof());
    }

    SUBCASE("XPath 3.1 nested comments (: ... :)") {
        constexpr std::u8string_view expr =
            u8"(: outer (: inner :) comment :) xs:string";

        sylvanmats::primeval::LexerStream stream(compiledLexer, grammarSrc, expr);
        auto t0 = stream.next();
        CHECK(t0.kind == TOK_QNAME);
        CHECK(t0.text == u8"xs:string");
        CHECK(stream.next().is_eof());
    }
}

TEST_CASE("XPath31 ParserGenerator over xPath31ParserAST") {
    static constexpr char8_t g4LexerBuf[] = {
        #embed "XPath31Lexer.g4"
    };
    static constexpr char8_t g4ParserBuf[] = {
        #embed "XPath31Parser.g4"
    };

    static constexpr auto lexerAST  = sylvanmats::antlr4::parse::G4Reader::bake(g4LexerBuf);
    static constexpr auto parserAST = sylvanmats::antlr4::parse::G4Reader::bake(g4ParserBuf);

    static constexpr auto compiledLexer =
        sylvanmats::primeval::LexerGenerator<>::generate(g4LexerBuf, lexerAST);

    static constexpr auto compiledParser =
        sylvanmats::primeval::ParserGenerator<>::generate(
            g4ParserBuf,
            parserAST,
            g4LexerBuf,
            compiledLexer
        );

    constexpr std::u8string_view lexerSrc{g4LexerBuf, sizeof(g4LexerBuf)};
    constexpr std::u8string_view parserSrc{g4ParserBuf, sizeof(g4ParserBuf)};

    // 1. Compile-time rule & symbol checks
    static_assert(!compiledParser.empty());
    static_assert(compiledParser.size() > 80); // XPath 3.1 parser defines ~110+ rules

    static constexpr uint16_t RULE_XPATH    = compiledParser.rule_id<"xpath">(parserSrc);
    static constexpr uint16_t RULE_EXPR     = compiledParser.rule_id<"expr">(parserSrc);
    static constexpr uint16_t RULE_OR_EXPR  = compiledParser.rule_id<"orexpr">(parserSrc);
    static constexpr uint16_t RULE_AND_EXPR = compiledParser.rule_id<"andexpr">(parserSrc);
    static constexpr uint16_t RULE_PATH     = compiledParser.rule_id<"pathexpr">(parserSrc);

    static_assert(RULE_XPATH != 0);
    static_assert(RULE_EXPR != 0);
    static_assert(RULE_OR_EXPR != 0);
    static_assert(RULE_AND_EXPR != 0);
    static_assert(RULE_PATH != 0);

    // 2. Verify xpath entry rule links to expr + EOF
    constexpr auto* xpathRule = compiledParser.find_rule(RULE_XPATH);
    static_assert(xpathRule != nullptr);
    static_assert(xpathRule->atoms.size() == 2);
    static_assert(xpathRule->atoms[0].kind == sylvanmats::primeval::ParserAtomKind::nonterminal);
    static_assert(xpathRule->atoms[0].symbol_id == RULE_EXPR);
    static_assert(xpathRule->atoms[1].kind == sylvanmats::primeval::ParserAtomKind::eof_token);
    static_assert(xpathRule->atoms[1].symbol_id == 0);

    // 3. Verify terminal linking against compiledLexer.symbols (e.g., KW_OR in orexpr, KW_AND in andexpr)
    static constexpr uint16_t TOK_KW_OR  = compiledLexer.token_id<"KW_OR">(lexerSrc);
    static constexpr uint16_t TOK_KW_AND = compiledLexer.token_id<"KW_AND">(lexerSrc);

    constexpr auto* orRule  = compiledParser.find_rule(RULE_OR_EXPR);
    constexpr auto* andRule = compiledParser.find_rule(RULE_AND_EXPR);
    static_assert(orRule != nullptr);
    static_assert(andRule != nullptr);

    bool foundOrTerminal = false;
    for (size_t i = 0; i < orRule->atoms.size(); ++i) {
        if (orRule->atoms[i].kind == sylvanmats::primeval::ParserAtomKind::terminal &&
            orRule->atoms[i].symbol_id == TOK_KW_OR) {
            foundOrTerminal = true;
            break;
        }
    }
    CHECK(foundOrTerminal);

    bool foundAndTerminal = false;
    for (size_t i = 0; i < andRule->atoms.size(); ++i) {
        if (andRule->atoms[i].kind == sylvanmats::primeval::ParserAtomKind::terminal &&
            andRule->atoms[i].symbol_id == TOK_KW_AND) {
            foundAndTerminal = true;
            break;
        }
    }
    CHECK(foundAndTerminal);

    // 4. Verify every terminal atom across all parser rules resolved to a valid non-zero lexer token ID
    size_t unresolvedTerminals = 0;
    size_t leftRecursiveCount  = 0;
    for (size_t r = 0; r < compiledParser.size(); ++r) {
        const auto& rule = compiledParser[r];
        if (rule.is_left_recursive) {
            ++leftRecursiveCount;
        }
        for (size_t a = 0; a < rule.atoms.size(); ++a) {
            if (rule.atoms[a].kind == sylvanmats::primeval::ParserAtomKind::terminal &&
                rule.atoms[a].symbol_id == 0) {
                ++unresolvedTerminals;
            }
        }
    }
    CHECK(unresolvedTerminals == 0);
    MESSAGE("Total compiled parser rules: ", compiledParser.size(),
            " (left-recursive=", leftRecursiveCount, ")");
}

TEST_CASE("test toml parse"){
    std::filesystem::path filePath="../cpp_modules/grammars-v4/toml/TomlLexer.g4";
    std::filesystem::path directory="./";
    if(filePath.has_parent_path())
        directory=filePath.parent_path();
    sylvanmats::antlr4::parse::G4Reader g4Reader;
    g4Reader(filePath, [&directory](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
        std::string ns="sylvanmats::antlr4::parse";
        sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
        sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
        morpher(utf16, dagGraph);
        std::string&& content=codeGenerator();
        std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
        std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
        os.close();
   });
    // std::cout<<"toml parser"<<std::endl;
    std::filesystem::path stFilePath="../cpp_modules/grammars-v4/toml/TomlParser.g4";
    sylvanmats::antlr4::parse::G4Reader g4PReader;
    g4PReader(stFilePath, [&directory](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
        std::string ns="sylvanmats::antlr4::parse";
        sylvanmats::publishing::CodeGenerator<std::string> codeGenerator(ns);
        std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
        if(options.count(u"tokenVocab")){
            // std::cout<<"toml "<<utf16conv.to_bytes(options[u"tokenVocab"])<<" "<<codeGenerator.getParserClass()<<std::endl;
            codeGenerator.setTokenVocab(utf16conv.to_bytes(options[u"tokenVocab"]));
        }
        sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
        morpher(utf16, dagGraph);
        std::string&& content=codeGenerator();
        std::ofstream os("../tmp/"+codeGenerator.getParserClass()+".h");
        std::copy(content.begin(), content.end(), std::ostreambuf_iterator<char>(os));
        os.close();
    });
}

TEST_CASE("test tiny lexer"){
    auto start = std::chrono::high_resolution_clock::now();
    std::string content=R"(2*2
)";
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
    std::u16string utf16 = utf16conv.from_bytes(content);
    // sylvanmats::antlr4::tiny::TinyParser tinyParser;
    // tinyParser(utf16, [](sylvanmats::antlr4::tiny::LG& ldagGraph, sylvanmats::antlr4::tiny::PG& dagGraph){
    //     CHECK_EQ(graph::num_vertices(ldagGraph), 2);
    //     CHECK_EQ(graph::vertices(ldagGraph).size(), 2);
    //     CHECK_EQ(graph::num_edges(ldagGraph), 1);
    //     CHECK_EQ(graph::num_vertices(dagGraph), 2);
    //     CHECK_EQ(graph::vertices(dagGraph).size(), 2);
    //     CHECK_EQ(graph::num_edges(dagGraph), 1);
    // });
    auto end = std::chrono::high_resolution_clock::now();
    std::cout << "elapsed time: " << std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count()*1.0e-9 << "s\n";
}

TEST_CASE("test mini path parser"){
    auto start = std::chrono::high_resolution_clock::now();
    std::string content=R"('comment'4*4
)";
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
    std::u16string utf16 = utf16conv.from_bytes(content);
    // sylvanmats::antlr4::mini::MiniParser miniParser;
    // miniParser(utf16, [&utf16conv](sylvanmats::antlr4::mini::LG& ldagGraph, sylvanmats::antlr4::mini::PG& dagGraph){
    //     CHECK_EQ(graph::num_vertices(ldagGraph), 5);
    //     CHECK_EQ(graph::vertices(ldagGraph).size(), 5);
    //     CHECK_EQ(graph::num_edges(ldagGraph), 4);
    //     CHECK_EQ(graph::num_vertices(dagGraph), 3);
    //     CHECK_EQ(graph::vertices(dagGraph).size(), 3);
    //     CHECK_EQ(graph::num_edges(dagGraph), 2);

    //     auto it = std::ranges::find_if(dagGraph.vertex_ids(),
    //                              [&](auto u) { return dagGraph.vertex_value(u).id == 0; });
    //     graph::vertex_id_t<sylvanmats::antlr4::mini::PG> source=static_cast<graph::vertex_id_t<sylvanmats::antlr4::mini::PG>>(it - std::begin(dagGraph.vertex_ids()));
    //     //std::cout<<"source "<<(*it).index<<std::endl;
    //     std::valarray<int> distanceMap(graph::num_vertices(ldagGraph));
    //     distanceMap[0]=0;
    //     for(int i=1;i<distanceMap.size();i++)distanceMap[i]=std::numeric_limits<int>::min();
    //     for(auto u : graph::vertices(dagGraph)){
    //         auto& uv=graph::vertex_value(dagGraph, u);
    //         auto& luv=graph::vertex_value(ldagGraph, *graph::find_vertex(ldagGraph, uv.id));
    //         std::u16string uvStr(luv.start, luv.stop);
    //       std::cout<<" "<<uv.mode<<" "<<uv.parser_token<<" id="<<uv.id<<" "<<utf16conv.to_bytes(uvStr)<<std::endl;
    //         for(auto&& uve : graph::views::incidence(dagGraph, u)){
    //             auto v=*graph::find_vertex(dagGraph, uve.target_id);
    //             auto& vv=graph::vertex_value(dagGraph, v);
    //             distanceMap[vv.id] = std::max(distanceMap[vv.id], distanceMap[uv.id] + 1);//weight(u, v))
    //         }
    //     }
    //     int longestIndex=0;
    //     int maxDistance=0;
    //     for(int i=1;i<distanceMap.size();i++)
    //         if(maxDistance<distanceMap[i]){maxDistance=distanceMap[i];longestIndex=1;}
    //     std::cout<<"longest "<<longestIndex<<" "<<distanceMap[longestIndex]<<std::endl;
    //     auto dfs = graph::views::vertices_dfs(dagGraph, source);
    //     for (auto&& [u] : dfs) {
    //         auto& uv=graph::vertex_value(dagGraph, u);
    //       size_t currentId=uv.id;
    //       size_t depth=dfs.depth();
    //         auto& lov=graph::vertex_value(ldagGraph, *graph::adj_list::find_vertex(ldagGraph, uv.id));
    //         std::u16string vvStr(lov.start, lov.stop);
    //       std::cout<<" "<<uv.mode<<" "<<uv.parser_token<<" id="<<currentId<<" "<<depth<<" "<<utf16conv.to_bytes(vvStr)<<std::endl;
    //     }
    // });
    auto end = std::chrono::high_resolution_clock::now();
    std::cout << "elapsed time: " << std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count()*1.0e-9 << "s\n";
}

TEST_CASE("try generated ANTLR4 lexer"){
    std::filesystem::path filePath="../cpp_modules/grammars-v4/toml/TomlLexer.g4";
    std::filesystem::path directory="./";
    if(filePath.has_parent_path())
        directory=filePath.parent_path();
    // sylvanmats::antlr4::antlrv4::ANTLRv4Lexer lexer;
    // std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
    // const int fdAntlr = open(filePath.c_str(), O_RDONLY);
    // mio::mmap_source mmapAntlr(fdAntlr, 0, mio::map_entire_file);
    // std::u16string utf16 = utf16conv.from_bytes(mmapAntlr.begin());
    // lexer(utf16, [](sylvanmats::antlr4::antlr4::LG& ldagGraph){
    //     CHECK_EQ(graph::num_vertices(ldagGraph), 2);
    //     CHECK_EQ(graph::vertices(ldagGraph).size(), 2);
    //     CHECK_EQ(graph::num_edges(ldagGraph), 1);
    // });
}

}

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#define DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING
#include <doctest/doctest.h>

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

// #include "antlrv4/ANTLRv4Lexer.h"
#include "io/tiny/TinyParser.h"
#include "io/mini/MiniParser.h"
#include "graph/views/dfs.hpp"

#include "mio/mmap.hpp"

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
    constexpr char8_t g4XPath31LexerBuffer[] ={
#embed "XPath31Lexer.g4"
        };

    constexpr char8_t g4XPath31ParserBuffer[] ={
#embed "XPath31Parser.g4"
        };

    REQUIRE(sizeof(g4XPath31LexerBuffer)>2);
    REQUIRE(sizeof(g4XPath31ParserBuffer)>2);
    using XPath31LexerType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4XPath31LexerBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4XPath31LexerBuffer)>>;
    using XPath31ParserType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4XPath31ParserBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4XPath31ParserBuffer)>>;
    static constexpr XPath31LexerType xPath31LexerAST = sylvanmats::antlr4::parse::G4Reader::bake(g4XPath31LexerBuffer);
    static constexpr XPath31ParserType xPath31ParserAST = sylvanmats::antlr4::parse::G4Reader::bake(g4XPath31ParserBuffer);
    CHECK_EQ(std::get<0>(xPath31LexerAST).size(), 86007);
    CHECK_EQ(std::get<1>(xPath31LexerAST).size(), 86006);
    static constexpr cairns::fixed_string<std::max(size_t{16384}, sizeof(g4XPath31LexerBuffer) * 16)> astGraph = sylvanmats::antlr4::parse::G4Reader::print<XPath31LexerType, sizeof(g4XPath31LexerBuffer) * 16>(xPath31LexerAST);
    const std::string_view lexerView = astGraph.view();
    std::cout << lexerView<<std::endl;
    CHECK_EQ(std::get<0>(xPath31ParserAST).size(), 86007);
    CHECK_EQ(std::get<1>(xPath31ParserAST).size(), 86006);
    static constexpr cairns::fixed_string<std::max(size_t{16384}, sizeof(g4XPath31ParserBuffer) * 16)> astParserGraph = sylvanmats::antlr4::parse::G4Reader::print<XPath31ParserType, sizeof(g4XPath31ParserBuffer) * 16>(xPath31ParserAST);
    const std::string_view parserView = astParserGraph.view();
    std::cout << parserView<<std::endl;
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
    sylvanmats::antlr4::tiny::TinyParser tinyParser;
    tinyParser(utf16, [](sylvanmats::antlr4::tiny::LG& ldagGraph, sylvanmats::antlr4::tiny::PG& dagGraph){
        CHECK_EQ(graph::num_vertices(ldagGraph), 2);
        CHECK_EQ(graph::vertices(ldagGraph).size(), 2);
        CHECK_EQ(graph::num_edges(ldagGraph), 1);
        CHECK_EQ(graph::num_vertices(dagGraph), 2);
        CHECK_EQ(graph::vertices(dagGraph).size(), 2);
        CHECK_EQ(graph::num_edges(dagGraph), 1);
    });
    auto end = std::chrono::high_resolution_clock::now();
    std::cout << "elapsed time: " << std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count()*1.0e-9 << "s\n";
}

TEST_CASE("test mini path parser"){
    auto start = std::chrono::high_resolution_clock::now();
    std::string content=R"('comment'4*4
)";
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> utf16conv;
    std::u16string utf16 = utf16conv.from_bytes(content);
    sylvanmats::antlr4::mini::MiniParser miniParser;
    miniParser(utf16, [&utf16conv](sylvanmats::antlr4::mini::LG& ldagGraph, sylvanmats::antlr4::mini::PG& dagGraph){
        CHECK_EQ(graph::num_vertices(ldagGraph), 5);
        CHECK_EQ(graph::vertices(ldagGraph).size(), 5);
        CHECK_EQ(graph::num_edges(ldagGraph), 4);
        CHECK_EQ(graph::num_vertices(dagGraph), 3);
        CHECK_EQ(graph::vertices(dagGraph).size(), 3);
        CHECK_EQ(graph::num_edges(dagGraph), 2);

        auto it = std::ranges::find_if(dagGraph.vertex_ids(),
                                 [&](auto u) { return dagGraph.vertex_value(u).id == 0; });
        graph::vertex_id_t<sylvanmats::antlr4::mini::PG> source=static_cast<graph::vertex_id_t<sylvanmats::antlr4::mini::PG>>(it - std::begin(dagGraph.vertex_ids()));
        //std::cout<<"source "<<(*it).index<<std::endl;
        std::valarray<int> distanceMap(graph::num_vertices(ldagGraph));
        distanceMap[0]=0;
        for(int i=1;i<distanceMap.size();i++)distanceMap[i]=std::numeric_limits<int>::min();
        for(auto u : graph::vertices(dagGraph)){
            auto& uv=graph::vertex_value(dagGraph, u);
            auto& luv=graph::vertex_value(ldagGraph, *graph::find_vertex(ldagGraph, uv.id));
            std::u16string uvStr(luv.start, luv.stop);
          std::cout<<" "<<uv.mode<<" "<<uv.parser_token<<" id="<<uv.id<<" "<<utf16conv.to_bytes(uvStr)<<std::endl;
            for(auto&& uve : graph::views::incidence(dagGraph, u)){
                auto v=*graph::find_vertex(dagGraph, uve.target_id);
                auto& vv=graph::vertex_value(dagGraph, v);
                distanceMap[vv.id] = std::max(distanceMap[vv.id], distanceMap[uv.id] + 1);//weight(u, v))
            }
        }
        int longestIndex=0;
        int maxDistance=0;
        for(int i=1;i<distanceMap.size();i++)
            if(maxDistance<distanceMap[i]){maxDistance=distanceMap[i];longestIndex=1;}
        std::cout<<"longest "<<longestIndex<<" "<<distanceMap[longestIndex]<<std::endl;
        auto dfs = graph::views::vertices_dfs(dagGraph, source);
        for (auto&& [u] : dfs) {
            auto& uv=graph::vertex_value(dagGraph, u);
          size_t currentId=uv.id;
          size_t depth=dfs.depth();
            auto& lov=graph::vertex_value(ldagGraph, *graph::adj_list::find_vertex(ldagGraph, uv.id));
            std::u16string vvStr(lov.start, lov.stop);
          std::cout<<" "<<uv.mode<<" "<<uv.parser_token<<" id="<<currentId<<" "<<depth<<" "<<utf16conv.to_bytes(vvStr)<<std::endl;
        }
    });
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

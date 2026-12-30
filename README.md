[![Test Status](https://github.com/DataDriven-CAM/antlr4-thresher/actions/workflows/test.yml/badge.svg)](https://github.com/DataDriven-CAM/antlr4-thresher/actions/workflows/test.yml)
# antlr4-thresher lexer/parser in c++ compiler

Compile-time g4 reader and lexerparser generator using modern c++ advantages.

## To build and test

Note: currently working on a new package manager to use on this package.  Other managers should still 
work(as far as they do) as https://github.com/DataDriven-CAM/cnpm.git is based on the package.json npm format.

### cnpm building

```
cnpm  install

cnpm lib

#building and running unit tests
cnpm test

```
This also allows you to compile & parse your text where the parser is created compile-time.

Important compiler switches:
```
 -std=c++26 -fcontracts -freflection --embed-dir=$(MODULE_DIRECTORY)/grammars-v4/xpath/xpath31
```
### Example compile-time use:
```
    constexpr char8_t g4XPath31LexerBuffer[] ={
#embed "XPath31Lexer.g4"
        };

    constexpr char8_t g4XPath31ParserBuffer[] ={
#embed "XPath31Parser.g4"
        };

    using XPath31LexerType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4XPath31LexerBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4XPath31LexerBuffer)>>;
    using XPath31ParserType = std::tuple<cairns::fixed_stack<std::tuple<size_t, sylvanmats::metaphrase::g4_marker>, sizeof(g4XPath31ParserBuffer)>, cairns::fixed_stack<std::tuple<size_t, size_t, sylvanmats::metaphrase::EDGE_KIND, sylvanmats::metaphrase::MODE_CONTEXT>, sizeof(g4XPath31ParserBuffer)>>;

    static constexpr XPath31LexerType xPath31LexerAST = sylvanmats::antlr4::parse::G4Reader::bake(g4XPath31LexerBuffer);
    static constexpr XPath31ParserType xPath31ParserAST = sylvanmats::antlr4::parse::G4Reader::bake(g4XPath31ParserBuffer);


```
default namespace "sylvanmats::primeval"

You can define your token enum or get them from the lexer and parser. I supoose it is time to write some documentation and example up on a gh-pages.

### Initial sense of speed:

XPath31Lexer.g4 & XPath31Parser.g4 were generated at compile time andran over the 1367 xpath examples in:
```
    std::filesystem::path expressionsPath="../cpp_modules/grammars-v4/xpath/xpath31/examples/expressions.txt";
```
successfully timing
```
xpath3.1 expressions time: 0.0733663s loop time: 0.0735302s
```
on my G74Sx ubuntu 24_04. A benchmark comparison is beig setup.
This is 73.3 ms (~53.6 µs per expression, or ~18,600 expressions/sec) with zero heap allocations!


Note: implicit literals in parser rules are not supported

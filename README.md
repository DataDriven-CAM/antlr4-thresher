# antlr4-thresher lexer/parser in c++ 

Attempting compile-time g4 reader and parser generator using modern c++ advantages.

## To build and test

Note: currently working on a new package manager to use on this package.  Other managers should still 
work(as far as they do) as https://github.com/DataDriven-CAM/cnpm.git is based on the package.json npm format.

### cnpm building

```
cnpm  install

\# first time
cnpm urlcpp
cnpm zlib
cnpm ssl
cnpm json
cnpm xml

cnpm lib

#building and running unit tests
cnpm test

```
This also allows you to compile & parse your text where the parser is created compile-time.

Example compile-time use
```
    constexpr char8_t g4XPath31LexerBuffer[] ={
#embed "XPath31Lexer.g4"
        };

    constexpr char8_t g4XPath31ParserBuffer[] ={
#embed "XPath31Parser.g4"
        };

```
default namespace "sylvanmats::antlr4::parse"

Note: implicit literals in parser rules are not supported

#pragma once

#include <string>
#include <vector>
#include <map>
#include <set>

#include "cairns/fixed_string.h"
#include "cairns/fixed_stack.h"
#include "cairns/fixed_accumulator.h"

#include "metaphrase/SchemaType.h"

namespace sylvanmats::metaphrase{

    template <size_t BufferSize>
    class CairnMarker{
        private:
        static constexpr size_t MaxNodes = std::max(size_t{32}, BufferSize );
        static constexpr size_t MaxEdges    = MaxNodes;
        using ResultType = std::tuple<
            cairns::fixed_stack<std::tuple<size_t, g4_marker>, MaxNodes>,
            cairns::fixed_stack<std::tuple<size_t, size_t, EDGE_KIND, MODE_CONTEXT>, MaxEdges>
        >;

        public:
            CairnMarker() = default;
            CairnMarker(const CairnMarker& orig) = delete;
            CairnMarker(CairnMarker&& orig) = delete;
            virtual ~CairnMarker()= default;
            CairnMarker& operator=(const CairnMarker& orig) = delete;
            CairnMarker& operator=(CairnMarker&& orig) = delete;
            
            constexpr bool NameStartChar(std::u8string_view& buffer, size_t& cursor){
                return (buffer[cursor]>=u'A' && buffer[cursor]<=u'Z')
                        || (buffer[cursor]>=u'a' && buffer[cursor]<=u'z')
                        || (buffer[cursor]>=u'\u00C0' && buffer[cursor]<=u'\u00D6')
                        || (buffer[cursor]>=u'\u00D8' && buffer[cursor]<=u'\u00F6')
                        || (buffer[cursor]>=u'\u00F8' && buffer[cursor]<=u'\u02FF')
                        || (buffer[cursor]>=u'\u0370' && buffer[cursor]<=u'\u037D')
                        || (buffer[cursor]>=u'\u037F' && buffer[cursor]<=u'\u1FFF')
                        || (buffer[cursor]>=u'\u200C' && buffer[cursor]<=u'\u200D')
                        || (buffer[cursor]>=u'\u2070' && buffer[cursor]<=u'\u218F')
                        || (buffer[cursor]>=u'\u2C00' && buffer[cursor]<=u'\u2FEF')
                        || (buffer[cursor]>=u'\u3001' && buffer[cursor]<=u'\uD7FF')
                        || (buffer[cursor]>=u'\uF900' && buffer[cursor]<=u'\uFDCF')
                        || (buffer[cursor]>=u'\uFDF0' && buffer[cursor]<=u'\uFFFD');
            };

            constexpr bool NameChar(std::u8string_view& buffer, size_t& cursor){
                return NameStartChar(buffer, cursor)
                        || (buffer[cursor]>=u'/' && buffer[cursor]<=u'9')
                        || buffer[cursor]==u'_'
                        || (buffer[cursor]>=u'\u00B7' && buffer[cursor]<=u'\u0300')
                        || (buffer[cursor]>=u'\u0301' && buffer[cursor]<=u'\u036F')
                        || (buffer[cursor]>=u'\u203F' && buffer[cursor]<=u'\u2040');
            };

            constexpr ResultType operator()(std::u8string_view buffer){
                cairns::fixed_stack<std::tuple<size_t, g4_marker>, MaxNodes> vertices;
                cairns::fixed_stack<std::tuple<size_t, size_t, EDGE_KIND, MODE_CONTEXT>, MaxEdges> edges;
                cairns::fixed_stack<size_t, 64> parentStack;
                // cairns::fixed_stack<RawEdge, MaxNodes*2> raw_edges;
                size_t cursor = 0;
                vertices.emplace(0, g4_marker{.marker=CAIRN_MARKER_ROOT, .start=0, .end=0});
                parentStack.push(0);
                while(cursor<buffer.size()){
                    while (cursor < buffer.size() && 
                    (buffer[cursor]==' ' || buffer[cursor]=='\t' || 
                        buffer[cursor] == '\n' || buffer[cursor] == '\r')){
                        cursor++;
                    }
                    if (cursor >= buffer.size()) break;
                    if(buffer[cursor]=='/' && buffer[cursor+1]=='*' && (cursor==0 || buffer[cursor-1]=='\n')){
                        size_t startOffset=cursor;
                        while(cursor<buffer.size()-1 && !(buffer[cursor]=='*' && buffer[cursor+1]=='/')){cursor++;};
                        cursor++;
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_MULTILINE_COMMENT, .parent=parentStack.back(), .start=startOffset, .end=cursor});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                    }
                    if(buffer[cursor]=='/' && buffer[cursor+1]=='/' && (cursor==0 || buffer[cursor-1]=='\n')){
                        size_t startOffset=cursor;
                        while(cursor<buffer.size() && buffer[cursor]!='\n'){cursor++;};
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_LINE_COMMENT, .parent=parentStack.back(), .start=startOffset, .end=cursor});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                    }
                    else if(buffer[cursor]=='\''){
                        cursor++;
                        size_t startOffset=cursor;
                        while(cursor<buffer.size() && buffer[cursor]!='\''){if(buffer[cursor]=='\\'){cursor++;};cursor++;};
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_LITERAL, .parent=parentStack.back(), .start=startOffset, .end=cursor});
                        edges.emplace(parentStack.back(), idx1, EDGE_EQ, MODE_DEFAULT);
                        cursor++;
                        continue;
                    }
                    else if (buffer[cursor] == '{') {
                        size_t startOffset = cursor;
                        size_t brace_depth = 1;
                        cursor++; // skip opening '{'
                        while (cursor < buffer.size() && brace_depth > 0) {
                            if (buffer[cursor] == '{') {
                                brace_depth++;
                            } else if (buffer[cursor] == '}') {
                                brace_depth--;
                                if (brace_depth == 0) break;
                            }
                            cursor++;
                        }
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{
                            .marker = CAIRN_MARKER_RBRACE,
                            .parent = parentStack.back(),
                            .start  = startOffset,
                            .end    = cursor
                        });
                        edges.emplace(parentStack.back(), idx1, EDGE_EQ, MODE_DEFAULT);
                        if (cursor < buffer.size()) {
                            cursor++; // skip closing '}'
                        }
                        continue;
                    }
                    else if(buffer[cursor]=='('){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_RPARENTHESE, .parent=parentStack.back(), .start=cursor, .end=cursor});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                    }
                    else if(buffer[cursor]==')'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_LPARENTHESE, .parent=parentStack.back(), .start=cursor, .end=cursor});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        if(parentStack.size()>1)parentStack.pop();
                    }
                    else if(buffer[cursor]=='['){
                        cursor++;
                        size_t startOffset=cursor;
                        while(cursor<buffer.size() && buffer[cursor]!=']'){if(buffer[cursor]=='\\' &&(buffer[cursor+1]=='\\' || buffer[cursor+1]==']')){cursor++;};cursor++;};
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_RBRACKET, .parent=parentStack.back(), .start=startOffset, .end=cursor});
                        edges.emplace(parentStack.back(), idx1, EDGE_EQ, MODE_DEFAULT);
                        cursor++;
                        continue;
                    }
                    else if(buffer[cursor]==':'){
                        auto& prev_marker = std::get<1>(vertices.back());
                        parentStack.push(std::get<0>(vertices.back()));
                        std::u8string_view text=buffer.substr(std::get<1>(vertices.back()).start, std::get<1>(vertices.back()).end-std::get<1>(vertices.back()).start);
                        if (!text.empty()) {
                            if (text.at(0) >= u8'A' && text.at(0) <= u8'Z') {
                                prev_marker.marker = CAIRN_MARKER_LEXER_RULE;
                                if (prev_marker.parent < vertices.size() &&
                                    std::get<1>(vertices[prev_marker.parent]).marker == CAIRN_MARKER_FRAGMENT) {
                                    prev_marker.fragment = true;
                                }
                            } else if (text.at(0) >= u8'a' && text.at(0) <= u8'z') {
                                prev_marker.marker = CAIRN_MARKER_PARSER_RULE;
                            }
                        }
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_COLON, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                    }
                    else if(buffer[cursor]==';'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_SEMICOLON, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        while(parentStack.size()>1)parentStack.pop();
                    }
                    else if(buffer[cursor]==','){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_COMMA, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        // if(parentStack.size()>1)parentStack.pop();
                    }
                    else if(buffer[cursor]=='+'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_PLUS, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        // if(parentStack.size()>1)parentStack.pop();
                    }
                    else if(buffer[cursor]=='*'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_STAR, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        // if(parentStack.size()>1)parentStack.pop();
                    }
                    else if(buffer[cursor]=='?'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_QUESTION_MARK, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                    }
                    else if(buffer[cursor]=='|'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_ALT, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                    }
                    else if(buffer[cursor]=='-' && buffer[cursor+1]=='>'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_ARROW, .parent=parentStack.back(), .start=cursor, .end=cursor+2});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        cursor+=2;
                        continue;
                    }
                    else if(buffer[cursor]=='-'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_DASH, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                    }
                    else if(buffer[cursor]=='.' && buffer[cursor+1]=='.'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_DOT_DOT, .parent=parentStack.back(), .start=cursor, .end=cursor+2});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        cursor+=2;
                        continue;
                    }
                    else if(buffer[cursor]==','){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_COMMA, .parent=parentStack.back(), .start=cursor, .end=cursor+5});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                    }
                    else if(buffer[cursor]=='~'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_TILDE, .parent=parentStack.back(), .start=cursor, .end=cursor+1});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                    }
                    else if(buffer[cursor]=='\\'){
                        cursor++;
                    }
                    else if(buffer[cursor]=='l' && buffer[cursor+1]=='e' && buffer[cursor+2]=='x' && buffer[cursor+3]=='e' && buffer[cursor+4]=='r'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_LEXER, .parent=parentStack.back(), .start=cursor, .end=cursor+5});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=5;
                        continue;
                    }
                    else if(buffer[cursor]=='p' && buffer[cursor+1]=='a' && buffer[cursor+2]=='r' && buffer[cursor+3]=='s' && buffer[cursor+4]=='e' && buffer[cursor+5]=='r'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_PARSER, .parent=parentStack.back(), .start=cursor, .end=cursor+6});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=6;
                        continue;
                    }
                    else if(buffer[cursor]=='g' && buffer[cursor+1]=='r' && buffer[cursor+2]=='a' && buffer[cursor+3]=='m' && buffer[cursor+4]=='m' && buffer[cursor+5]=='a' && buffer[cursor+6]=='r'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_GRAMMAR, .parent=parentStack.back(), .start=cursor, .end=cursor+7});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=7;
                        continue;
                    }
                    else if(buffer[cursor]=='t' && buffer[cursor+1]=='o' && buffer[cursor+2]=='k' && buffer[cursor+3]=='e' && buffer[cursor+4]=='n' && buffer[cursor+5]=='s'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_TOKENS, .parent=parentStack.back(), .start=cursor, .end=cursor+6});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=6;
                        continue;
                    }
                    else if(buffer[cursor]=='o' && buffer[cursor+1]=='p' && buffer[cursor+2]=='t' && buffer[cursor+3]=='i' && buffer[cursor+4]=='o' && buffer[cursor+5]=='n' && buffer[cursor+6]=='s'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_OPTIONS, .parent=parentStack.back(), .start=cursor, .end=cursor+7});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=7;
                        continue;
                    }
                    else if(buffer[cursor]=='i' && buffer[cursor+1]=='m' && buffer[cursor+2]=='p' && buffer[cursor+3]=='o' && buffer[cursor+4]=='r' && buffer[cursor+5]=='t'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_IMPORT, .parent=parentStack.back(), .start=cursor, .end=cursor+6});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=6;
                        continue;
                    }
                    else if(buffer[cursor]=='c' && buffer[cursor+1]=='h' && buffer[cursor+2]=='a' && buffer[cursor+3]=='n' && buffer[cursor+4]=='n' && buffer[cursor+5]=='e' && buffer[cursor+6]=='l' && buffer[cursor+7]=='s'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_CHANNELS, .parent=parentStack.back(), .start=cursor, .end=cursor+8});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=8;
                        continue;
                    }
                    else if(buffer[cursor]=='f' && buffer[cursor+1]=='r' && buffer[cursor+2]=='a' && buffer[cursor+3]=='g' && buffer[cursor+4]=='m' && buffer[cursor+5]=='e' && buffer[cursor+6]=='n' && buffer[cursor+7]=='t'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_FRAGMENT, .parent=parentStack.back(), .start=cursor, .end=cursor+8});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=8;
                        continue;
                    }
                    else if(buffer[cursor]=='s' && buffer[cursor+1]=='k' && buffer[cursor+2]=='i' && buffer[cursor+3]=='p'){
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_SKIP, .parent=parentStack.back(), .start=cursor, .end=cursor+4});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        parentStack.push(std::get<0>(vertices.back()));
                        cursor+=4;
                        continue;
                    }
                    else if(NameStartChar(buffer, cursor)){
                        size_t startOffset=cursor;
                        do{
                        cursor++;
                        }while(cursor<buffer.size() && NameChar(buffer, cursor));
                        size_t idx1 = vertices.size();
                        vertices.emplace(idx1, g4_marker{.marker=CAIRN_MARKER_IDENTIFIER, .parent=parentStack.back(), .start=startOffset, .end=cursor});
                        edges.emplace(parentStack.back(), idx1,  EDGE_EQ, MODE_DEFAULT);
                        continue;
                    }
                    cursor++;
                }
            return ResultType{std::move(vertices), std::move(edges)};
            };
    };
}

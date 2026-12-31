#include <meta>
#include <execution>
#include <typeinfo>
#include <cxxabi.h>

#include "dsl/Morpher.h"
#include "publishing/CodeGenerator.h"
#include "parse/G4Reader.h"
#include "parse/LineColumnFinder.h"
 
// #include "graph/views/dfs.hpp"

namespace sylvanmats::dsl{
    Morpher::Morpher(std::filesystem::path& directory, sylvanmats::publishing::CodeGenerator<std::string>& codeGenerator) : directory (directory), codeGenerator (codeGenerator), currentMode({{u"DEFAULT"}}) {
        std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
        if(!codeGenerator.getTokenVocab().empty()){
            lexerInstance=cv.from_bytes(codeGenerator.getTokenVocab())+u".";
            lexerInstance.at(0)=std::tolower(lexerInstance.at(0));
            whileInc=u"lIndex<length && ";
            tempInc=u"if(lIndex+1<length){{lIndex++;}}";
        }
    }

    // void Morpher::operator()(std::u16string& g4Buffer, sylvanmats::antlr4::parse::G& dagGraph){
    //     std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //     auto itDag = std::ranges::find_if(dagGraph.vertex_ids(),
    //                              [&](auto u) { return dagGraph.vertex_value(u).token_start == sylvanmats::antlr4::parse::ROOT; });
    //     graph::vertex_id_t<sylvanmats::antlr4::parse::G> rid=static_cast<graph::vertex_id_t<sylvanmats::antlr4::parse::G>>(itDag - std::begin(dagGraph.vertex_ids()));
    //     auto v=*graph::find_vertex(dagGraph,rid);
    //     //std::cout<<"rid "<<rid<<" "<<graph::num_vertices(dagGraph)<<" "<<graph::num_edges(dagGraph)<<std::endl;
    //     this->operator()(g4Buffer, dagGraph, rid);
    //     std::unordered_map<graph::vertex_id_t<sylvanmats::antlr4::parse::G>, graph::vertex_id_t<sylvanmats::antlr4::parse::G>> current_path;
    //     std::vector<std::vector<graph::vertex_id_t<sylvanmats::antlr4::parse::G>>> all_dead_end_paths;
        
    //     auto dfs = graph::views::edges_dfs(dagGraph, rid);
    //     for (auto&& [uv] : dfs) {
    //         auto u=*graph::find_vertex(dagGraph, graph::source_id(dagGraph,uv));
    //         auto v=*graph::find_vertex(dagGraph, graph::target_id(dagGraph,uv));
    //         //std::cout<<" "<<graph::source_id(dagGraph,uv)<<"->"<<graph::target_id(dagGraph,uv)<<std::endl;
    //         auto uid=graph::source_id(dagGraph,uv);
    //         auto vid=graph::target_id(dagGraph,uv);
    //         auto& uVal=graph::vertex_value(dagGraph, u);
    //         current_path[vid] = uid;
    //         std::u16string uvStr(uVal.start, uVal.stop);
    //         //std::cout<<"dfs visit "<<cv.to_bytes(uvStr)<<" "<<uVal.token_start<<" "<<size(graph::edges(dagGraph, u))<<std::endl;
    //         if (graph::out_degree(dagGraph, vid) == 0) {
    //             std::vector<graph::vertex_id_t<sylvanmats::antlr4::parse::G>> path;
    //             for (graph::vertex_id_t<sylvanmats::antlr4::parse::G> curr = vid; ; curr = current_path[curr]) {
    //                 path.push_back(curr);
    //                 if (curr == rid){current_path.clear(); break; }
    //             }
    //             std::reverse(path.begin(), path.end());
    //             all_dead_end_paths.push_back(path);
    //         }
    //     }
    //     std::cout<<"all_dead_end_paths size: "<<all_dead_end_paths.size()<<std::endl;
    //     // for(auto&& path : all_dead_end_paths) {
    //     //     std::cout << "Dead-end path: ";
    //     //     for (auto vid : path) {
    //     //         auto& vVal = graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, vid));
    //     //         std::u16string vStr(vVal.start, vVal.stop);
    //     //         std::cout << cv.to_bytes(vStr) << " (" << vVal.token_start << ") -> ";
    //     //     }
    //     //     std::cout << "END" << std::endl;
    //     // }
    // }

    // void Morpher::operator()(std::u16string& g4Buffer, sylvanmats::antlr4::parse::G& dagGraph, graph::vertex_id_t<sylvanmats::antlr4::parse::G> vid){
    //     std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //     std::vector<std::u16string> expr{std::u16string{}};
    //     std::u16string slabel{};
    //     std::u16string label{};
    //     std::vector<std::string_view>&& enumList=inject_graph(dagGraph, tokens);
    //     bool frag=false;
    //     auto u=*graph::find_vertex(dagGraph,vid);
    //     //std::cout<<"num u's "<<graph::num_vertices(dagGraph)<<" "<<graph::num_edges(dagGraph, u)<<std::endl;
    //     for (auto&& oe : graph::views::incidence(dagGraph, u)) {
    //         auto o=*graph::find_vertex(dagGraph, oe.target_id);
    //         /*int status;
    //         char*realname = abi::__cxa_demangle(typeid(o).name(), nullptr, nullptr, &status);
    //         std::cout<<"o type: "<<typeid(o).name()<< " => "<<realname<<std::endl;
    //         free(realname);*/
    //         auto& nu=graph::vertex_value(dagGraph, u);
    //         auto& nv=graph::vertex_value(dagGraph, o);
    //     std::u16string idlabel{};
    //         idlabel.assign(nu.start, nu.stop);
    //         //std::cout<<"nu ts "<<nu.token_start<<" "<<(nu.stop-nu.start)<<" "<<(nv.stop-nv.start)<<" "<<cv.to_bytes(idlabel)<<"\t\t"<<cv.to_bytes(label)<<" o inc edges#: "<<size(graph::edges(dagGraph, o))<<std::endl;
    //         // if(nu.token_start==sylvanmats::antlr4::parse::ID){
    //         //     slabel.assign(nu.start, nu.stop);
    //         // }
    //         if(nv.token_start==sylvanmats::antlr4::parse::ID){
    //             if(expr.size()>=2)expr.resize(1);
    //             if(!expr.back().empty())expr.back().clear();
    //             label.assign(nv.start, nv.stop);
    //             if(slabel.empty())slabel.assign(nv.start, nv.stop);
    //             frag=nv.frag;
    //         }
    //         else if(nv.token_start==sylvanmats::antlr4::parse::COLON && !label.empty()){
    //             //slabel.assign(nu.start, nu.stop);
    //             expr.push_back(std::u16string{});
    //             recurseLexerRule(g4Buffer, dagGraph, oe.target_id, expr);
    //             if(expr.back().empty())expr.back()=u"false";
    //             std::u16string exprLine{};
    //             for(std::u16string& entry : expr){exprLine.append(entry);}
    //             std::u16string cT=tokenPrefix+label;
    //             std::u16string parentT=tokenPrefix+slabel;
    //             std::transform(cT.cbegin(), cT.cend(), cT.begin(), [](const char16_t& c){return std::toupper(c);});
    //             std::transform(parentT.cbegin(), parentT.cend(), parentT.begin(), [](const char16_t& c){return std::toupper(c);});
    //             //std::cout<<cv.to_bytes(label)<<" "<<cv.to_bytes(slabel)<<" COLON: "<<" "<<frag<<std::endl;
    //             std::string mode=(!currentMode.empty()) ? cv.to_bytes(currentMode.back()): "";
    //             if(std::isupper(label.at(0)))
    //                 codeGenerator.appendLexerRuleClass(cv.to_bytes(label), mode, cv.to_bytes(cT), frag, cv.to_bytes(exprLine));
    //             else
    //                 codeGenerator.appendParserRuleClass(cv.to_bytes(label), "", cv.to_bytes(parentT), cv.to_bytes(cT), frag, cv.to_bytes(exprLine));
    //             codeGenerator.appendToken(cv.to_bytes(cT));
    //             label.clear();
    //             frag=false;
    //             skip=false;
    //         }
    //         else if(nv.token_start==sylvanmats::antlr4::parse::IMPORT){
    //             // std::cout<<"token==IMPORT "<<size(graph::edges(dagGraph, o))<<std::endl;
    //             for (auto&& ge : graph::views::incidence(dagGraph, o)){
    //                 auto g=*graph::find_vertex(dagGraph, ge.target_id);
    //                 auto& gv=graph::vertex_value(dagGraph, g);
    //                 if(gv.token_start==sylvanmats::antlr4::parse::ID){
    //                 std::u16string lexStr(gv.start, gv.stop);
    //                 std::filesystem::path importFile=cv.to_bytes(lexStr)+".g4";
    //                 std::filesystem::path importPath=directory/importFile;
    //                 std::string primaryParserClass=codeGenerator.getParserClass();
    //                 // std::cout<<primaryParserClass<<" token==IMPORT "<<importPath.string()<<" "<<size(graph::edges(dagGraph, o))<<std::endl;
    //                 sylvanmats::antlr4::parse::G4Reader g4Reader;
    //                 g4Reader(importPath, [&](std::u16string& utf16, std::unordered_map<std::u16string, std::u16string>& options, sylvanmats::antlr4::parse::G& dagGraph){
    //                     sylvanmats::dsl::Morpher morpher(directory, codeGenerator);
    //                     morpher(utf16, dagGraph);
    //                 });
    //                 codeGenerator.setParserClass(primaryParserClass);

    //                 }
    //             }
    //         }
    //         else if(nv.token_start==sylvanmats::antlr4::parse::LEXER || nv.token_start==sylvanmats::antlr4::parse::PARSER){
    //             //std::u16string lexStr(nv.start, nv.stop);
    //             //std::cout<<"token==LEXER/PARSER "<<cv.to_bytes(lexStr)<<" "<<size(graph::edges(dagGraph, o))<<std::endl;
    //             if(nv.token_start==sylvanmats::antlr4::parse::PARSER){
    //                 tokenPrefix=u"PARSER_";
    //                 codeGenerator.setTokenPrefix(cv.to_bytes(tokenPrefix));
    //             }
    //             codeGenerator.appendToken(cv.to_bytes(tokenPrefix+u"ROOT"));
    //             for (auto&& ge : graph::views::incidence(dagGraph, o)){
    //             auto g=*graph::find_vertex(dagGraph, ge.target_id);
    //             auto& gv=graph::vertex_value(dagGraph, g);
    //             if(gv.token_start==sylvanmats::antlr4::parse::GRAMMAR){
    //                 //std::cout<<"token==GRAMMAR "<<" "<<size(graph::edges(dagGraph, g))<<std::endl;
    //                 for (auto&& ie : graph::views::incidence(dagGraph, g)){
    //                 auto i=*graph::find_vertex(dagGraph, ie.target_id);
    //                 auto& iv=graph::vertex_value(dagGraph, i);
    //                 if(iv.token_start==sylvanmats::antlr4::parse::SEMI)continue;
    //                 std::u16string parserClass(iv.start, iv.stop);
    //                 //std::cout<<"parserClass "<<cv.to_bytes(parserClass)<<std::endl;
    //                 codeGenerator.setParserClass(cv.to_bytes(parserClass));
    //                 }
    //             }
    //             }
    //         }
    //         else if(nv.token_start==sylvanmats::antlr4::parse::MODE){
    //             for (auto&& ipe : graph::views::incidence(dagGraph, o)){
    //                 auto ip=*graph::find_vertex(dagGraph, ipe.target_id);
    //                 auto& ipv=graph::vertex_value(dagGraph, ip);
    //                 std::u16string ipvStr(ipv.start, ipv.stop);
    //                 if(ipv.token_start==sylvanmats::antlr4::parse::ID){
    //                 // std::cout<<"mode push to "<<cv.to_bytes(ipvStr)<<std::endl;
    //                 currentMode.push_back(ipvStr);
    //                 }
    //             }                                
    //         }
    //     }
    // }

    // bool Morpher::recurseLexerRule(std::u16string& g4Buffer, sylvanmats::antlr4::parse::G& dagGraph, graph::vertex_id_t<sylvanmats::antlr4::parse::G> sourceid, std::vector<std::u16string>& expr){
    //     bool ret=false;
    //     bool rangeOn=false;
    //     auto source=*graph::find_vertex(dagGraph,sourceid);
    //         auto& sv=graph::vertex_value(dagGraph, source);
    //     int count=0;
    //     for (auto&& se : graph::views::incidence(dagGraph, source)){
    //         auto v=*graph::find_vertex(dagGraph, se.target_id);
    //         auto& vv=graph::vertex_value(dagGraph, v);
    //         std::u16string vvStr(vv.start, vv.stop);
    //         // {
    //         //     std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //         // std::u16string vvStr(vv.start, vv.stop);
    //         // std::cout<<" to "<<vv.token_start<<" "<<cv.to_bytes(vvStr)<<" "<<sylvanmats::antlr4::parse::PLUS<<" "<<(vv.token_start==sylvanmats::antlr4::parse::PLUS)<<std::endl;
    //         // }
    //         if(vv.token_start==sylvanmats::antlr4::parse::ID){
    //             auto& vp=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id+1));
    //             auto& vm=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id-1));
    //             std::u16string expr2(vv.start, vv.stop);
    //             if(expr2.compare(u"EOF")==0)expr2=u"EndOfFile";
    //             if(vm.token_start!=sylvanmats::antlr4::parse::COLON && vm.token_start!=sylvanmats::antlr4::parse::PIPE && vm.token_start!=sylvanmats::antlr4::parse::LPAREN && vm.token_start!=sylvanmats::antlr4::parse::NOT && vm.token_start!=sylvanmats::antlr4::parse::ROOT){expr.back()+=u" && ";orReset=u"";}
    //             else if(vm.token_start==sylvanmats::antlr4::parse::RPAREN){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"";}
    //             if(vp.token_start==sylvanmats::antlr4::parse::PLUS){expr.push_back(std::u16string{});expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=false;while("+whileInc;}
    //             else if(vp.token_start==sylvanmats::antlr4::parse::STAR){
    //                 if(!lexerInstance.empty()){
    //                     expr.push_back(std::u16string{});expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=true;int progressIndex=index;while("+whileInc;
    //                 }
    //                 else
    //                     expr.push_back(std::u16string{});expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=true;while("+whileInc;

    //             }
    //             else {expr.push_back(std::u16string{});expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=false;if(";}
    //             orReset=u"";
    //             if(!lexerInstance.empty()){
    //                 if(std::isupper(expr2.at(0))){
    //                     std::transform(expr2.cbegin(), expr2.cend(), expr2.begin(), [](const char16_t& c){return std::toupper(c);});
    //                     expr.back()+=u"[&]()->bool{bool ret=graph::vertex_value(ldagGraph, *graph::find_vertex(ldagGraph, lIndex)).token_start==LEXER_"+expr2+u"? true : false; if(ret){"+tempInc+u";}return ret;}()){ret=true;}return ret;}()";
    //                 }
    //                 else
    //                     expr.back()+=expr2+u"(ldagGraph, lIndex, length)){ret=true;}return ret;}()";
    //             }
    //             else{
    //                 expr.back()+=expr2+u"(temp).success){ret=true;}return ret;}()";
    //             }
    //             if(vp.token_start==sylvanmats::antlr4::parse::PLUS){if(expr.size()>=2){expr[expr.size()-2]+=expr.back();expr.pop_back();}}
    //             else if(vp.token_start==sylvanmats::antlr4::parse::STAR){if(expr.size()>=2){expr[expr.size()-2]+=expr.back();expr.pop_back();}}
    //             else {if(expr.size()>=2){expr[expr.size()-2]+=expr.back();expr.pop_back();}}
    //            //std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //            //if(vp.token_start==sylvanmats::antlr4::parse::QUESTION)std::cout<<"recurse ID "<<cv.to_bytes(expr.back())<<" "<<(vp.token_start==sylvanmats::antlr4::parse::QUESTION)<<std::endl;
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::LPAREN){
    //             auto& vm=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id-1));
    //             if(vm.token_start!=sylvanmats::antlr4::parse::COLON && vm.token_start!=sylvanmats::antlr4::parse::PIPE && vm.token_start!=sylvanmats::antlr4::parse::LPAREN && vm.token_start!=sylvanmats::antlr4::parse::ROOT){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             expr.push_back(std::u16string{});
    //             if(expr.size()<2)expr.push_back(std::u16string{});
    //             // std::cout<<"LPAREN "<<expr.size()<<std::endl;
    //             expr.back()+=u"(";
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::RPAREN){
    //             expr.back()+=u")";
    //             auto& vp=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id+1));
    //             auto& vm=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id-1));
    //             if(vp.token_start==sylvanmats::antlr4::parse::PLUS){
    //                 if(expr.size()>=2){expr[expr.size()-2]+=u"[&]()->bool{"+orReset+u"bool ret=false;while("+whileInc+expr.back()+u"){ ret=true;}return ret;}()";expr.pop_back();}
    //             }
    //             else if(vp.token_start==sylvanmats::antlr4::parse::STAR){
    //              std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //          std::u16string vmStr(vm.start, vm.stop);
    //                 // std::cout<<expr.size()<<" RPAREN STAR "<<cv.to_bytes(vmStr)<<std::endl;
    //                 if(!lexerInstance.empty()){
    //                     if(expr.size()>=2){expr[expr.size()-2]+=u"[&]()->bool{"+orReset+u"bool ret=true;int progressIndex=index;while("+whileInc+expr.back()+u"){if(lIndex<=progressIndex)ret=false; else ret=true;}return ret;}()";expr.pop_back();}
    //                 }
    //                 else
    //                     if(expr.size()>=2){expr[expr.size()-2]+=u"[&]()->bool{"+orReset+u"bool ret=true;while("+whileInc+expr.back()+u"){ret=true;}return ret;}()";expr.pop_back();}

    //             }
    //             else {
    //                 if(expr.size()>=2){expr[expr.size()-2]+=u"[&]()->bool{"+orReset+u"bool ret=false;if("+expr.back()+u"){ ret=true;}return ret;}()";expr.pop_back();}
    //             }
    //             orReset=u"";
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::LBRACK){
    //             std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //             std::u16string vvStr(vv.start, vv.stop);
    //             size_t endRBrack=size(graph::views::incidence(dagGraph, v));
    //             if(endRBrack==0){
    //                 sylvanmats::antlr4::parse::LineColumnFinder lineColumnFinder;
    //                 auto&& [line, column]=lineColumnFinder(g4Buffer, vv.start);
    //                 throw Exception("morphing failure: "+cv.to_bytes(vvStr)+" has no edges. Ln "+std::to_string(line)+",Col "+std::to_string(column));
    //             }
    //             //for (auto&& be : graph::views::incidence(dagGraph, v))endRBrack++;
    //             auto& vp=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id+endRBrack+1));
    //             auto& vm=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id-1));
    //             std::u16string vmStr(vm.start, vm.stop);
    //             std::u16string vpStr(vp.start, vp.stop);
    //             // std::cout<<cv.to_bytes(vmStr)<<" start "<<cv.to_bytes(vpStr)<<" "<<endRBrack<<std::endl;
    //             expr.push_back(std::u16string{});
    //             if(vm.token_start!=sylvanmats::antlr4::parse::COLON && vm.token_start!=sylvanmats::antlr4::parse::PIPE && vm.token_start!=sylvanmats::antlr4::parse::LPAREN && vm.token_start!=sylvanmats::antlr4::parse::LBRACK && vm.token_start!=sylvanmats::antlr4::parse::NOT && vm.token_start!=sylvanmats::antlr4::parse::ROOT){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             else if(vm.token_start==sylvanmats::antlr4::parse::RPAREN){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             else if(vm.token_start==sylvanmats::antlr4::parse::RBRACK){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             else if(vm.token_start==sylvanmats::antlr4::parse::STRING_LITERAL){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             if(vp.token_start==sylvanmats::antlr4::parse::PLUS)expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=false;while("+whileInc;
    //             else if(vp.token_start==sylvanmats::antlr4::parse::STAR)expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=true;while("+whileInc;
    //             else if(vp.token_start==sylvanmats::antlr4::parse::QUESTION)expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=";
    //             else expr.back()+=u"[&]()->bool{"+orReset+u"bool ret=(";
    //             orReset=u"";
    //             if(vm.token_start==sylvanmats::antlr4::parse::NOT)expr.back()+=u"!(";
    //             // std::u16string innerStr(vm.start, vp.stop);
    //             // sylvanmats::antlr4::parse::LineColumnFinder lineColumnFinder;
    //             // auto&& [line, column]=lineColumnFinder(g4Buffer, vv.start);
    //             // std::cout<<std::to_string(line)<<" "<<std::to_string(column)<<" lbrack "<<cv.to_bytes(innerStr)<<" "<<(vm.token_start==sylvanmats::antlr4::parse::NOT)<<" "<<size(graph::edges(dagGraph, v))<<" "<<size(graph::edges(dagGraph, v))<<std::endl;
    //             for (auto&& be : graph::views::incidence(dagGraph, v)){
    //                 auto b=*graph::find_vertex(dagGraph, be.target_id);
    //                 auto& bv=graph::vertex_value(dagGraph, b);
    //                 if(bv.token_start==sylvanmats::antlr4::parse::ARGUMENT){
    //                 std::u16string expr2(bv.start, bv.stop);
    //             std::u16string label2{};
    //             label2=expr2;
    //             // std::cout<<endRBrack<<" arg "<<cv.to_bytes(label2)<<std::endl;

    //                 if(expr2.compare(u"]")==0)break;
    //                 for(std::u16string::iterator itC=expr2.begin();itC!=expr2.end();itC++){
    //                     bool esc=false;
    //                     if((*itC)==u'\\'){itC++;esc=true;}
    //                     if((*itC)==u'+' && (*std::next(itC))==u'-'){
    //                         expr.back()+=u"(*temp)==u'";
    //                         expr.back()+=std::u16string(1, (*itC));
    //                         expr.back()+=u"' || (*temp)==u'";
    //                         itC++;
    //                         expr.back()+=std::u16string(1, (*itC));
    //                         expr.back()+=u"'";
    //                     }
    //                     else if((*itC)==u'-' && (*std::next(itC))!=u']')expr.back()+=u"&& ";
    //                     else if((*std::next(itC))==u'-'){
    //                         expr.back()+=u"(*temp)>=u'";
    //                         if(esc || (*itC)==L'\'')expr.back()+=u"\\";
    //                         expr.back()+=std::u16string(1, (*itC));
    //                         expr.back()+=u"' ";
    //                     }
    //                     else if((*std::prev(itC))==u'-'){
    //                         expr.back()+=u"(*temp)<=u'";
    //                         if(esc || (*itC)==u'\'')expr.back()+=u"\\";
    //                         expr.back()+=std::u16string(1, (*itC));
    //                         expr.back()+=u"' ";
    //                         if(std::next(itC)!=expr2.end())expr.back()+=u" || ";
    //                     }
    //                     else {
    //                         expr.back()+=u"(*temp)==u'";
    //                         if(esc || (*itC)==u'\'')expr.back()+=(u"\\");
    //                         else if(esc || (*itC)==u'"')expr.back()+=(u"\\");
    //                         expr.back()+=std::u16string(1, (*itC));
    //                         expr.back()+=u"' ";
    //                         if(std::next(itC)!=expr2.end())expr.back()+=u" || ";
    //                         // std::cout<<endRBrack<<"else arg "<<cv.to_bytes(expr.back())<<std::endl;
    //                     }
    //                 }
    //             }
    //             }
    //             if(vm.token_start==sylvanmats::antlr4::parse::NOT)expr.back()+=u")";
    //             if(vp.token_start==sylvanmats::antlr4::parse::PLUS)expr.back()+=u"){temp++;ret=true;}return ret;}()";
    //             else if(vp.token_start==sylvanmats::antlr4::parse::STAR)expr.back()+=u"){temp++;ret=true;}return ret;}()";
    //             else if(vp.token_start==sylvanmats::antlr4::parse::QUESTION)expr.back()+=u"? true : false; if(ret){return true;}else{ return true;}}()";
    //             else expr.back()+=u")? true:false; if(ret)temp++;return ret;}()";
    //             if(expr.size()>=2){expr[expr.size()-2]+=expr.back();
    //             expr.pop_back();}
    //             //std::u16string label{};
    //             //label=expr.back();
    //             //std::cout<<endRBrack<<" lbrack "<<cv.to_bytes(label)<<std::endl;
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::RBRACK || vv.token_start==sylvanmats::antlr4::parse::ARGUMENT){  
    //             //std::cout<<" rbrack "<<std::endl;
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::PIPE){
    //             if(!lexerInstance.empty())orReset=u"index=lIndex;";
    //             expr.back()+=u" || ";
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::NOT){
    //             auto& vm=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id-1));
    //             if(vm.token_start!=sylvanmats::antlr4::parse::COLON && vm.token_start!=sylvanmats::antlr4::parse::PIPE && vm.token_start!=sylvanmats::antlr4::parse::LPAREN && vm.token_start!=sylvanmats::antlr4::parse::LBRACK && vm.token_start!=sylvanmats::antlr4::parse::NOT && vm.token_start!=sylvanmats::antlr4::parse::ROOT){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             else if(vm.token_start==sylvanmats::antlr4::parse::RPAREN){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             else if(vm.token_start==sylvanmats::antlr4::parse::RBRACK){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             else if(vm.token_start==sylvanmats::antlr4::parse::STRING_LITERAL){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             //expr.push_back(std::u16string{});
    //             //expr.back()+=u" !";
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::PLUS){
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::STAR){
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::QUESTION){
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::RANGE){
    //             rangeOn=true;
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::RARROW){
    //             //rangeOn=true;
    //             auto& vp=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id+1));
    //             //std::cout<<vv.token_start<<" rarrow "<<size(graph::edges(dagGraph, v))<<" "<<vp.token_start<<" "<<(vp.token_start==sylvanmats::antlr4::parse::SKIP)<<std::endl;
    //             if(vp.token_start==sylvanmats::antlr4::parse::SKIP){
    //                 if(!lexerInstance.empty())expr.back()+=u";skippable=true";
    //                 else expr.back()+=u";skippable=true";
    //             }
    //             else if(vp.token_start==sylvanmats::antlr4::parse::PUSH_MODE){
    //                 std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //                 if(size(graph::views::incidence(dagGraph, v))>0){
    //                     for (auto&& pe : graph::views::incidence(dagGraph, v)){
    //                         auto p=*graph::find_vertex(dagGraph, pe.target_id);
    //                         auto& pv=graph::vertex_value(dagGraph, p);
    //                         std::u16string pvStr(pv.start, pv.stop);
    //                         // std::cout<<"arg? "<<size(graph::edges(dagGraph, p))<<(cv.to_bytes(pvStr))<<std::endl;
    //                         if(pv.token_start==sylvanmats::antlr4::parse::LPAREN){
    //                             for (auto&& ipe : graph::views::incidence(dagGraph, p)){
    //                                 auto ip=*graph::find_vertex(dagGraph, ipe.target_id);
    //                                 auto& ipv=graph::vertex_value(dagGraph, ip);
    //                                 std::u16string ipvStr(ipv.start, ipv.stop);
    //                                 if(ipv.token_start==sylvanmats::antlr4::parse::ID){
    //                                 std::cout<<"push to "<<cv.to_bytes(ipvStr)<<std::endl;
    //                                 // currentMode.push_back(ipvStr);
    //                                 if(!lexerInstance.empty())expr.back()+=u";pushable=true;nextMode="+ipvStr;
    //                                 else expr.back()+=u";pushable=true;nextMode="+ipvStr;
    //                                 }
    //                             }                                
    //                         }
    //                     }
    //                 }
    //             }
    //             else if(vp.token_start==sylvanmats::antlr4::parse::POP_MODE){
    //                 //if(!currentMode.empty())currentMode.pop_back();
    //                 if(!lexerInstance.empty())expr.back()+=u";poppable=true";
    //                 else expr.back()+=u";poppable=true";
    //             }
    //             break;
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::STRING_LITERAL){
    //             auto vp=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id+1));
    //             auto vm=graph::vertex_value(dagGraph, *graph::find_vertex(dagGraph, se.target_id-1));
    //             std::u16string expr2(vv.start, vv.stop);
    //             if(vm.token_start!=sylvanmats::antlr4::parse::COLON && vm.token_start!=sylvanmats::antlr4::parse::PIPE && vm.token_start!=sylvanmats::antlr4::parse::LPAREN && vm.token_start!=sylvanmats::antlr4::parse::ROOT){expr.back()+=u" && ";if(!lexerInstance.empty())orReset=u"lIndex=index;";}
    //             std::u16string expr3{};
    //             if( expr2.size()<3){}
    //             else if(expr2.size()>=9 && expr2.at(1)==u'\\' && expr2.at(2)==u'u' && expr2.at(3)==u'{' && expr2.at(expr2.size()-2)==u'}'){
    //                 std::u16string digitCode=expr2.substr(4, expr2.size()-6);
    //                 std::u16string lowerDigitCode=digitCode.substr(digitCode.size()-4);
    //                 std::u16string upperDigitCode=digitCode.substr(0, digitCode.size()-4);
    //                 if(upperDigitCode.size()<4)upperDigitCode=std::u16string(4-upperDigitCode.size(), u'0')+upperDigitCode;
    //                 std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //                 //std::cout<<"morph SL "<<cv.to_bytes(digitCode)<<" "<<cv.to_bytes(lowerDigitCode)<<" upperDigitCode:"<<cv.to_bytes(upperDigitCode)<<std::endl;
    //                 if(vp.token_start==sylvanmats::antlr4::parse::RANGE){
    //             //auto& vm3=graph::vertex_value(dagGraph, dagGraph[graph::target_id(dagGraph, se)-2]);
    //             //if(vm3.token_start!=sylvanmats::antlr4::parse::COLON && vm3.token_start!=sylvanmats::antlr4::parse::PIPE && vm3.token_start!=sylvanmats::antlr4::parse::LPAREN && vm3.token_start!=sylvanmats::antlr4::parse::ROOT)expr.back()+=u" && ";
    //             //else if(vm3.token_start==sylvanmats::antlr4::parse::RPAREN)expr.back()+=u" && ";
    //             //auto& vp3=graph::vertex_value(dagGraph, dagGraph[graph::target_id(dagGraph, se)+3]);
    //             //if(vp3.token_start==sylvanmats::antlr4::parse::PLUS)expr.back()+=u"[&]()->bool{bool ret=false;while("+whileInc;
    //             //else if(vp3.token_start==sylvanmats::antlr4::parse::STAR)expr.back()+=u"[&]()->bool{bool ret=true;while("+whileInc;
    //             //else if(vp3.token_start==sylvanmats::antlr4::parse::QUESTION)expr.back()+=u"[&]()->bool{bool ret=";
    //                      expr3+=u"[&]()->bool{if((*temp)>'\\u"+upperDigitCode+u"' || ((*temp)=='\\u"+upperDigitCode+u"' && (*(temp+1))>='\\u"+lowerDigitCode+u"')){return true;}else return false;}()";
    //                 }
    //                 else if(vm.token_start==sylvanmats::antlr4::parse::RANGE){
    //                     expr3+=u"[&]()->bool{if((*temp)<'\\u"+upperDigitCode+u"' || ((*temp)=='\\u"+upperDigitCode+u"' && (*(temp+1))<='\\u"+lowerDigitCode+u"')){temp+=2;return true;}else return false;}()";
    //                 }
    //                 else
    //                     expr3+=u"[&]()->bool{"+orReset+u"bool ret=((*temp)=='\\u"+upperDigitCode+u"' && (*(temp+1))=='\\u"+lowerDigitCode+u"')? true:false;if(ret{temp+=2;return true;}else return false;}()";
    //             }
    //             else if(expr2.size()==3 || (expr2.size()==4 && expr2.at(1)==u'\\') || (expr2.size()==8 && expr2.at(1)==u'\\' && expr2.at(2)==u'u')){
    //                 //std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //                 //std::cout<<"morph SL "<<cv.to_bytes(expr2)<<" "<<(graph::target_id(dagGraph, se)+1)<<" "<<graph::target_id(dagGraph, se)<<" "<<(graph::target_id(dagGraph, se)-1)<<" "<<vp.token_start<<" "<<vm.token_start<<" "<<sylvanmats::antlr4::parse::RANGE<<std::endl;
    //             //auto& vp3=graph::vertex_value(dagGraph, dagGraph[graph::target_id(dagGraph, se)+3]);
    //             std::u16string eRet=(vp.token_start==sylvanmats::antlr4::parse::QUESTION || vp.token_start==sylvanmats::antlr4::parse::STAR)? u"true" : u"false";
    //                 if(vp.token_start==sylvanmats::antlr4::parse::RANGE){
    //             //auto& vm3=graph::vertex_value(dagGraph, dagGraph[graph::target_id(dagGraph, se)-2]);
    //             //if(vm3.token_start!=sylvanmats::antlr4::parse::COLON && vm3.token_start!=sylvanmats::antlr4::parse::PIPE && vm3.token_start!=sylvanmats::antlr4::parse::LPAREN && vm3.token_start!=sylvanmats::antlr4::parse::ROOT)expr.back()+=u" && ";
    //             //else if(vm3.token_start==sylvanmats::antlr4::parse::RPAREN)expr.back()+=u" && ";
    //             //if(vp3.token_start==sylvanmats::antlr4::parse::PLUS)expr.back()+=u"[&]()->bool{bool ret=false;while("+whileInc;
    //             //else if(vp3.token_start==sylvanmats::antlr4::parse::STAR)expr.back()+=u"[&]()->bool{bool ret=true;while("+whileInc;
    //             //else if(vp3.token_start==sylvanmats::antlr4::parse::QUESTION)expr.back()+=u"[&]()->bool{bool ret=";
    //                    expr3+=u"[&]()->bool{if((*temp)>=u"+expr2+u"){temp++;return true;}else return "+eRet+u";}()";
    //                 }
    //                 else if(vm.token_start==sylvanmats::antlr4::parse::RANGE){
    //                     expr3+=u"[&]()->bool{if((*temp)<=u"+expr2+u"){temp++;return true;}else return "+eRet+u";}()";
    //                 }
    //                 else
    //                     expr3+=u"[&]()->bool{if((*temp)==u"+expr2+u"){temp++;return true;}else return "+eRet+u";}()";
    //             }
    //             else if(expr2.size()>3){
    //                         std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //                 std::u16string text(std::next(expr2.begin()), std::prev(expr2.end()));
    //                 size_t offset=text.find(u"\"");
    //                 while(offset!=std::u16string::npos){
    //                     text.insert(text.find(u"\""), 1, u'\\');
    //                     offset=text.find(u"\"", offset+2);
    //                 }
    //                 //expr2.at(0)=u'"';
    //                 //expr2.at(expr2.size()-1)=u'"';
    //                 if(vp.token_start==sylvanmats::antlr4::parse::RANGE){
    //             //auto& vm3=graph::vertex_value(dagGraph, dagGraph[graph::target_id(dagGraph, se)-2]);
    //             //if(vm3.token_start!=sylvanmats::antlr4::parse::COLON && vm3.token_start!=sylvanmats::antlr4::parse::PIPE && vm3.token_start!=sylvanmats::antlr4::parse::LPAREN && vm3.token_start!=sylvanmats::antlr4::parse::ROOT)expr.back()+=u" && ";
    //             //else if(vm3.token_start==sylvanmats::antlr4::parse::RPAREN)expr.back()+=u" && ";
    //             //auto& vp3=graph::vertex_value(dagGraph, dagGraph[graph::target_id(dagGraph, se)+3]);
    //             //if(vp3.token_start==sylvanmats::antlr4::parse::PLUS)expr.back()+=u"[&]()->bool{bool ret=false;while("+whileInc;
    //             //else if(vp3.token_start==sylvanmats::antlr4::parse::STAR)expr.back()+=u"[&]()->bool{bool ret=true;while(";
    //             //else if(vp3.token_start==sylvanmats::antlr4::parse::QUESTION)expr.back()+=u"[&]()->bool{bool ret=";
    //                     expr3+=u"std::u16ncmp(&(*temp), u\""+text+u"\", "+cv.from_bytes(std::to_string(text.size()))+u")==0";
    //                 }
    //                 else if(vm.token_start==sylvanmats::antlr4::parse::RANGE){
    //                     expr3+=u"std::u16ncmp(&(*temp), u\""+text+u"\", "+cv.from_bytes(std::to_string(text.size()))+u")==0";
    //                 }
    //                 else
    //                     expr3+=u"[&]()->bool{if(std::u16ncmp(&(*temp), u\""+text+u"\", "+cv.from_bytes(std::to_string(text.size()))+u")==0){std::advance(temp,"+cv.from_bytes(std::to_string(text.size()))+u");return true;}else return false;}()";
    //             }
    //             if(lexerInstance.empty()){
    //                 expr.back()+=expr3;
    //                 orReset=u"";
    //             }
    //             else {
    //                 //std::string implicitStr="IMPLICIT"+std::to_string(implicitCount);
    //                 std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //                 //std::u16string cT=u"LEXER_"+cv.from_bytes(implicitStr);
    //                 sylvanmats::antlr4::parse::LineColumnFinder lineColumnFinder;
    //                 auto&& [line, column]=lineColumnFinder(g4Buffer, vv.start);
    //                 throw Exception("Implicit literal "+cv.to_bytes(expr2)+" not supported. Ln "+std::to_string(line)+",Col "+std::to_string(column));
    //             //std::transform(cT.cbegin(), cT.cend(), cT.begin(), [](const char16_t& c){return std::toupper(c);});
    //             std::u16string mode=/*(!currentMode.empty()) ? currentMode.back():*/ u"";
    //                 // implicits.push_back(std::make_tuple(cv.from_bytes(implicitStr), mode, cT, expr3));
    //                 // expr.back()+=u"[&]()->bool{bool ret=false;if(";    
    //                 // expr.back()+=u"[&]()->bool{bool ret=graph::vertex_value(ldagGraph, ldagGraph[lIndex]).token_start=="+cT+u"? true : false; if(ret){"+tempInc+u";}return ret;}()){ret=true;}return ret;}()";
    //                 //     //expr.back()+=u" /* Implicit lexer literal "+expr2+u" */ true ";
    //                 // implicitCount++;
    //             }
    //             rangeOn=false;
    //         }
    //         else if(vv.token_start==sylvanmats::antlr4::parse::LBRACE){
    //             for (auto&& be : graph::views::incidence(dagGraph, v)){
    //                 auto b=*graph::find_vertex(dagGraph, be.target_id);
    //                 auto& bv=graph::vertex_value(dagGraph, b);
    //                 if(bv.token_start==sylvanmats::antlr4::parse::RBRACE){
    //                     std::u16string expr2(vv.stop+1, bv.start-1);
    //     std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> cv;
    //                     std::cout<<"morph RBRACE "<<cv.to_bytes(expr2)<<std::endl;
    //                     expr.back()+=expr2;
    //                 }
    //             }

    //         }
    //         if(size(graph::views::incidence(dagGraph, v))>0){recurseLexerRule(g4Buffer, dagGraph, se.target_id, expr);}
    //         count++;
    //     }
    //     return ret;
    // }

}

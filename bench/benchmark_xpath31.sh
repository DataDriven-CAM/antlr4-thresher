export JAVA_HOME=/home/roger/jdk-21
export PATH=$JAVA_HOME/bin:$PATH
#rm -rf /tmp/bench_xpath31
mkdir -p /tmp/bench_xpath31
cp ../cpp_modules/grammars-v4/xpath/xpath31/examples/expressions.txt /tmp/bench_xpath31/
#cp ../cpp_modules/grammars-v4/xpath/xpath31/XPath31Lexer.g4 /tmp/bench_xpath31/
#cp ../cpp_modules/grammars-v4/xpath/xpath31/XPath31Parser.g4 /tmp/bench_xpath31/
cp benchmark_xpath31.cpp /tmp/bench_xpath31/
export CLASSPATH=`pwd`/../cpp_modules/antlr4/tool/target/antlr4-4.13.3-SNAPSHOT-complete.jar
cd /tmp/bench_xpath31

# 1. Remove Java superClass=XPath31ParserBase; so XPath31Parser inherits directly from antlr4::Parser
#sed -i 's/superClass[[:space:]]*=[[:space:]]*[^;]*;//g' /tmp/bench_xpath31/XPath31Parser.g4

# 2. Replace Java semantic predicate { this.IsFuncCall() }? with C++-valid { true }?
#sed -i 's/{[^}]*}?/{ true }?/g' /tmp/bench_xpath31/XPath31Parser.g4

#java -Xmx500M -cp $CLASSPATH org.antlr.v4.Tool -Dlanguage=Cpp -no-visitor -no-listener -o /tmp/bench_xpath31/gen -package gen XPath31Lexer.g4 XPath31Parser.g4

~/Software/gcc-dev/dist/bin/g++ -std=c++26 -O3 -DNDEBUG \
    -freflection -fcontracts -fcontract-evaluation-semantic=ignore \
    -fconstexpr-ops-limit=134217728 \
    --embed-dir=/tmp/bench_xpath31 \
    --embed-dir=/home/roger/sylvanmats/antlr4-thresher/cpp_modules/grammars-v4/antlr/antlr4 \
    --embed-dir=/home/roger/sylvanmats/antlr4-thresher/cpp_modules/grammars-v4/xpath/xpath31 \
    -I/home/roger/sylvanmats/antlr4-thresher/include \
    -I/home/roger/sylvanmats/antlr4-thresher/external/cairns/include \
    -I/tmp/bench_xpath31/gen \
    -I/home/roger/.cnpm/cpp_modules/antlr4/runtime/Cpp/run/include/antlr4-runtime \
    -I/home/roger/.cnpm/cpp_modules/expected/include \
    -I/home/roger/.cnpm/cpp_modules/graph-v3/include \
    /tmp/bench_xpath31/benchmark_xpath31.cpp \
    /tmp/bench_xpath31/gen/XPath31Lexer.cpp \
    /tmp/bench_xpath31/gen/XPath31Parser.cpp \
    /home/roger/sylvanmats/antlr4-thresher/build/src/parse/G4Reader.o \
    -L/home/roger/sylvanmats/antlr4-thresher \
    -L/home/roger/.cnpm/cpp_modules/antlr4/runtime/Cpp/run/lib -lantlr4thresher -lantlr4-runtime -lstdc++exp -pthread \
    -o /tmp/bench_xpath31/benchmark_xpath31

export LD_LIBRARY_PATH=/home/roger/sylvanmats/antlr4-thresher:/home/roger/.cnpm/cpp_modules/antlr4/runtime/Cpp/run/lib:~/Software/gcc-dev/dist/lib64:$LD_LIBRARY_PATH
/tmp/bench_xpath31/benchmark_xpath31

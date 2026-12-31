
MODULE_DIRECTORY ?= ../cpp_modules/
OPT_FLAGS ?= -O3 -fhardened

all: LDFLAGS= -fuse-ld=gold -L../  -lantlr4thresher -lc -lstdc++exp -lz -ldl -pthread 
all: build/src/formatting_test.o build/src/generator_test.o build/src/metaphrase_test.o build/src/test.o
	$(CXX) $(LDFLAGS) build/src/formatting_test.o build/src/generator_test.o build/src/metaphrase_test.o build/src/test.o  $(wildcard build/src/parse/*.o) $(wildcard build/src/dsl/*.o) $(wildcard build/src/publishing/*.o) ../build/src/parse/G4Reader.o  -o test

build/src/formatting_test.o: CXXFLAGS= -DNDEBUG $(OPT_FLAGS) -pthread -std=c++26 -fconcepts-diagnostics-depth=2 -I../include -I$(MODULE_DIRECTORY)/doctest -I../src -I../src/parsing -I$(MODULE_DIRECTORY)/mio/include -I$(MODULE_DIRECTORY)/expected/include -I$(MODULE_DIRECTORY)/graph-v3/include -I$(MODULE_DIRECTORY)/zlib/dist/include -I$(MODULE_DIRECTORY)/antlr4/runtime/Cpp/run/include/antlr4-runtime -MMD -Wl,--allow-multiple-definition
build/src/formatting_test.o: src/formatting_test.cpp
	$(CXX) $(CXXFLAGS) -c -o build/src/formatting_test.o src/formatting_test.cpp

build/src/generator_test.o: CXXFLAGS= -DNDEBUG $(OPT_FLAGS) -pthread -std=c++26 -fconcepts-diagnostics-depth=2 -I../include -I./include -I$(MODULE_DIRECTORY)/doctest -I../src -I../src/parsing -I$(MODULE_DIRECTORY)/mio/include -I$(MODULE_DIRECTORY)/expected/include -I$(MODULE_DIRECTORY)/graph-v3/include -I$(MODULE_DIRECTORY)/zlib/dist/include -MMD -Wl,--allow-multiple-definition
build/src/generator_test.o: src/generator_test.cpp
	$(CXX) $(CXXFLAGS) -c -o build/src/generator_test.o src/generator_test.cpp

build/src/metaphrase_test.o: CXXFLAGS= -DNDEBUG $(OPT_FLAGS) -pthread -std=c++26 -fconstexpr-ops-limit=2000000000 -fconstexpr-loop-limit=200000 -fconstexpr-depth=100000 -fcontracts -freflection --embed-dir=$(MODULE_DIRECTORY)/grammars-v4/antlr/antlr4 --embed-dir=$(MODULE_DIRECTORY)/grammars-v4/xpath/xpath31 -fconcepts-diagnostics-depth=2 -I../include -I../external/cairns/include -I$(MODULE_DIRECTORY)/doctest -I../src -I../src/parsing -I$(MODULE_DIRECTORY)/mio/include -I$(MODULE_DIRECTORY)/expected/include -I$(MODULE_DIRECTORY)/graph-v3/include -I$(MODULE_DIRECTORY)/zlib/dist/include -MMD -Wl,--allow-multiple-definition
build/src/metaphrase_test.o: src/metaphrase_test.cpp
	$(CXX) $(CXXFLAGS) -c -o build/src/metaphrase_test.o src/metaphrase_test.cpp

-include build/src/test.d
build/src/test.o: CXXFLAGS= -DNDEBUG $(OPT_FLAGS) -pthread -std=c++26 -fconstexpr-ops-limit=2000000000 -fconstexpr-loop-limit=200000 -fconstexpr-depth=100000 -fcontracts -freflection --embed-dir=$(MODULE_DIRECTORY)/grammars-v4/antlr/antlr4 --embed-dir=$(MODULE_DIRECTORY)/grammars-v4/xpath/xpath31 -I../tmp -I./include -I../include -I../external/cairns/include -I$(MODULE_DIRECTORY)/fmt/dist/include -I$(MODULE_DIRECTORY)/expected/include -I$(MODULE_DIRECTORY)/graph-v3/include -I$(MODULE_DIRECTORY)/mio/include -I$(MODULE_DIRECTORY)/doctest -MMD -MP
build/src/test.o: src/test.cpp
	pwd
	$(CXX) $(CXXFLAGS) -c -o build/src/test.o src/test.cpp 

clean:

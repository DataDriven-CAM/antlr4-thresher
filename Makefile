ext=so
libprefix=lib
ifeq ($(OS),Windows_NT)
  ext=dll
  libprefix=
endif
LD=ld.exe

MODULE_DIRECTORY ?= ./cpp_modules/
OPT_FLAGS ?= -O3 -fhardened

all: build/src/parse/G4Reader.o build/src/dsl/Morpher.o $(libprefix)antlr4thresher.$(ext)
$(libprefix)antlr4thresher.$(ext): CXXFLAGS= -DNDEBUG $(OPT_FLAGS) -pthread -std=c++26 -fcontracts -freflection --embed-dir=$(MODULE_DIRECTORY)/grammars-g4/antlr/antlr4 -Iinclude -MMD 
$(libprefix)antlr4thresher.$(ext): LDFLAGS= -shared  -Wl,--allow-multiple-definition -L`pwd` -lc -lstdc++exp 
ifeq ($(OS),Windows_NT)
$(libprefix)antlr4thresher.$(ext): LDFLAGS=" -Wl,--export-all-symbols ${LDFLAGS}"
endif
$(libprefix)antlr4thresher.$(ext): build/src/parse/G4Reader.o build/src/dsl/Morpher.o 
	@mkdir -p $(@D)
	#ld --help
	$(CXX) $(LDFLAGS) -o $(libprefix)antlr4thresher.$(ext) $(wildcard build/src/parse/*.o)  $(wildcard build/src/dsl/*.o)

-include build/src/parse/G4Reader.d
build/src/parse/G4Reader.o: CXXFLAGS= -DNDEBUG $(OPT_FLAGS) -fPIC -pthread -std=c++26 -fconstexpr-ops-limit=2000000000 -fconstexpr-loop-limit=200000 -fconstexpr-depth=100000 -fcontracts -freflection --embed-dir=./cpp_modules/grammars-v4/antlr/antlr4 -I./include -I./external/cairns/include -I$(MODULE_DIRECTORY)/fmt/dist/include -I$(MODULE_DIRECTORY)/expected/include -I$(MODULE_DIRECTORY)/graph-v3/include -I$(MODULE_DIRECTORY)/mio/include -MMD -MP
build/src/parse/G4Reader.o: ./src/parse/G4Reader.cpp 
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c -o build/src/parse/G4Reader.o ./src/parse/G4Reader.cpp

build/src/dsl/Morpher.o: CXXFLAGS= -DNDEBUG $(OPT_FLAGS) -fPIC -pthread -fcontracts -freflection -std=c++26  --embed-dir=./cpp_modules/grammars-v4/antlr/antlr4 -I./include -I./external/cairns/include -I$(MODULE_DIRECTORY)/fmt/dist/include -I$(MODULE_DIRECTORY)/expected/include -I$(MODULE_DIRECTORY)/graph-v3/include -I$(MODULE_DIRECTORY)/mio/include -MMD -MP
build/src/dsl/Morpher.o: ./src/dsl/Morpher.cpp 
	pwd
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c -o build/src/dsl/Morpher.o ./src/dsl/Morpher.cpp

clean:
	rm -rf build


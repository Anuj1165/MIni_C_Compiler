CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
LIB_SRC  := $(filter-out src/main.cpp,$(wildcard src/*.cpp))
LIB_OBJ  := $(patsubst src/%.cpp,build/%.o,$(LIB_SRC))

all: build/minicc

build/%.o: src/%.cpp $(wildcard src/*.hpp)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/minicc: $(LIB_OBJ) build/main.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/tests: tests/test_minicc.cpp $(LIB_OBJ)
	$(CXX) $(CXXFLAGS) -Isrc -DEXAMPLES_DIR='"$(CURDIR)/examples"' $^ -o $@

test: build/tests
	./build/tests

demo: build/minicc
	./build/minicc examples/optdemo.mc --emit-ir --stats

clean:
	rm -rf build

.PHONY: all test demo clean

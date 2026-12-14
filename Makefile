LLVM_CONFIG ?= llvm-config
CFLAGS ?= -O2 -Wall -Wextra -pedantic
CXXFLAGS ?= -O2 -Wall
.PHONY: all clean test compare llvm
all: cvm build/cvmpp build/cvmscan build/cvmparse build/cvmgen build/cvmld

cvm: src/vm.c src/core.c src/cvm.h src/isa.h
	$(CC) $(CFLAGS) -std=c89 -pedantic-errors src/vm.c src/core.c -o $@

build/backend: src/backend.cpp src/isa.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) $$($(LLVM_CONFIG) --cxxflags) -std=c++17 $< -o $@ $$($(LLVM_CONFIG) --ldflags --libs core irreader --system-libs)
	ln -sf "$$($(LLVM_CONFIG) --bindir)/clang" build/clang

test: all
	CC="$(CC)" sh tests/pipeline.sh

clean:
	rm -rf build cvm

build/cvmld: src/link.c
build/cvmpp: src/pp.c
build/cvmscan: src/scan.c
build/cvmparse: src/parse.c
build/cvmgen: src/gen.c
build/cvmld build/cvmpp build/cvmscan build/cvmparse build/cvmgen: src/common.h src/tree.h src/lex.h src/isa.h src/cvm.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c89 -pedantic-errors $(filter %.c,$^) -o $@

llvm: cvm build/backend

compare: test
	python3 tests/test.py

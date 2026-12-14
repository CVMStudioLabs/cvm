LLVM_CONFIG ?= llvm-config
CFLAGS ?= -O2 -Wall -Wextra -pedantic
CXXFLAGS ?= -O2 -Wall

TOOLS = bin/cvmpp bin/cvmscan bin/cvmparse bin/cvmgen bin/cvmld
HEADERS = src/common.h src/tree.h src/lex.h src/isa.h src/cvm.h src/opt.h src/alu.h src/profile.h src/debug.h src/names.h

.PHONY: all clean test compare llvm
all: bin/cvm bin/cvmdbg bin/cvmcc $(TOOLS) lib

bin lib build/make:
	mkdir -p $@

build/make/%.o: src/%.c $(HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@

lib/libcvm_core.a: build/make/core.o build/make/profile.o build/make/step.o | lib
	$(AR) rcs build/make/libcvm_core.a $^
	mv build/make/libcvm_core.a $@

build/make/profile.o: src/core.c $(HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -DCVM_PROFILE -c $< -o $@

build/make/step.o: src/core.c $(HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -DCVM_STEP -c $< -o $@

build/make/sim.o build/make/vm.o build/make/dbg.o: src/sim.h include/cvm_devices.h

bin/cvmdbg: build/make/dbg.o build/make/sim.o lib/libcvm_core.a | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bin/cvm: build/make/vm.o build/make/sim.o lib/libcvm_core.a | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bin/cvmld: build/make/link.o
bin/cvmpp: build/make/pp.o
bin/cvmscan: build/make/scan.o
bin/cvmparse: build/make/parse.o
bin/cvmgen: build/make/gen.o build/make/opt.o
$(TOOLS): | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bin/cvmcc: | $(TOOLS)
bin/cvmcc-llvm: | bin/backend bin/clang
bin/cvmcc bin/cvmcc-llvm: bin/%: src/%.sh | bin build/make
	cp $< $@
	chmod +x $@

llvm: bin/cvm bin/cvmcc-llvm bin/backend bin/clang

build/make/backend.o: src/backend.cpp src/isa.h | build/make
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $$($(LLVM_CONFIG) --cxxflags) -std=c++17 -c $< -o $@

bin/backend: build/make/backend.o | bin
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $< -o $@ $$($(LLVM_CONFIG) --ldflags --libs core irreader --system-libs)

bin/clang: | bin
	ln -sf "$$($(LLVM_CONFIG) --bindir)/clang" $@

test: all
	CC="$(CC)" sh tests/pipeline.sh

compare: test
	python3 tests/test.py

clean:
	rm -rf bin lib build

.PHONY: benchmark bench
benchmark: all bin/cvmbench
	sh benchmarks/run.sh

bench: benchmark

build/make/runner.o: benchmarks/runner.c $(HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -std=c89 -pedantic-errors -c $< -o $@

bin/cvmbench: build/make/runner.o lib/libcvm_core.a | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

.PHONY: benchmark-python
benchmark-python: all bin/cvmbench
	python3 benchmarks/compare_python.py

CVM_FLOAT ?= ON
ifeq ($(CVM_FLOAT),OFF)
CPPFLAGS += -DCVM_NO_FLOAT
else
FP_LIBS = -lm
endif
LLVM_CONFIG ?= llvm-config
CFLAGS ?= -O2 -Wall -Wextra -pedantic
CXXFLAGS ?= -O2 -Wall

TOOLS = bin/cvmpp bin/cvmscan bin/cvmparse bin/cvmgen bin/cvmbasic bin/cvmld
HEADERS = src/fp_bits.h src/fp_ops.h src/gen_float.h src/tool_version.h src/cvm_version.h include/cvm_version.h src/checksum.h src/promote.h src/common.h src/tree.h src/lex.h src/isa.h src/cvm.h src/cvm_ir.h src/alu.h src/profile.h src/debug.h src/names.h

.PHONY: all clean test check compare llvm
all: lib/libm.cva bin/cvmpack bin/cvmlab bin/cvmstudio lib/libfixed.cva lib/libfixed_hal.cva lib/libguest.cva lib/libperipherals.cva bin/cvm bin/cvmagent bin/cvmdbg bin/cvmcc bin/cvmar $(TOOLS) lib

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

HAL_OBJECTS = $(addprefix build/make/hal/,$(addsuffix .o,hal fixed floating events console buffer gpio uart timer spi i2c))
HAL_HEADERS = src/hal/fixed_math.h $(wildcard libraries/fixed/*_impl.h) include/cvm_fixed_ops.h src/hal/decimal.h src/hal/math_ops.h include/cvm_math_ops.h src/fp_bits.h src/fp_ops.h src/cvm_version.h include/cvm_version.h src/hal/hal.h src/hal/events.h src/cvm.h include/cvm_stream.h include/cvm_devices.h
SIM_DIR = platform/linux/sim
SIM_HEADERS = src/sim/tmp102.h src/sim/i2c.h src/sim/emc2101.h src/sim/ssd1306.h
build/make/sim_%.o: src/sim/%.c $(SIM_HEADERS) $(HAL_HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@

lib/libcvm_sim.a: build/make/sim_tmp102.o build/make/sim_i2c.o build/make/sim_emc2101.o build/make/sim_ssd1306.o | lib
	$(AR) rcs build/make/libcvm_sim.a $^
	mv build/make/libcvm_sim.a $@

build/make/hal:
	mkdir -p $@

build/make/hal/%.o: src/hal/%.c $(HAL_HEADERS) | build/make/hal
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@

lib/libcvm_hal.a: $(HAL_OBJECTS) | lib
	$(AR) rcs build/make/libcvm_hal.a $^
	mv build/make/libcvm_hal.a $@

build/make/vm.o: src/bundle.h
build/make/agent.o build/make/vm.o build/make/dbg.o: override CPPFLAGS += -Isrc -I$(SIM_DIR)
build/make/agent.o build/make/vm.o build/make/dbg.o: $(SIM_DIR)/sim.h $(SIM_HEADERS) $(HAL_HEADERS)
build/make/replay.o: $(SIM_DIR)/replay.c $(SIM_DIR)/sim.h $(SIM_HEADERS) $(HAL_HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -std=c89 -pedantic-errors -c $< -o $@
build/make/sim.o: $(SIM_DIR)/sim.c $(SIM_DIR)/streams.h $(SIM_DIR)/sim.h $(SIM_HEADERS) $(HAL_HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -std=c89 -pedantic-errors -c $< -o $@

build/make/expr.o: src/debugger/expr.c src/debugger/expr.h src/debugger/source.h src/debugger/values.h src/alu.h src/promote.h | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@
build/make/screen.o: src/debugger/screen.c src/debugger/screen.h src/debugger/values.h src/debugger/source.h | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@
build/make/dbg.o: src/debugger/commands.h src/debugger/expr.h src/debugger/screen.h
build/make/dbg.o build/make/source.o: src/debugger/source.h src/debugger/values.h
build/make/values.o: src/debugger/values.c src/debugger/values.h src/debugger/source.h | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@
build/make/source.o: src/debugger/source.c src/debugger/source.h | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@

build/make/agent.o build/make/dbg.o: src/debugger/agent.h src/debugger/remote.h
build/make/remote.o build/make/target_agent.o: src/debugger/agent.h src/debugger/wire.h $(HEADERS)
build/make/target_agent.o: src/debugger/agent.c | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@
build/make/remote.o: src/debugger/remote.c src/debugger/remote.h | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c89 -pedantic-errors -c $< -o $@
bin/cvmagent: build/make/agent.o build/make/target_agent.o build/make/sim.o build/make/replay.o lib/libcvm_sim.a lib/libcvm_hal.a lib/libcvm_core.a | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(FP_LIBS) $(LDLIBS) -o $@

bin/cvmdbg: build/make/dbg.o build/make/remote.o build/make/source.o build/make/values.o build/make/expr.o build/make/screen.o build/make/sim.o build/make/replay.o lib/libcvm_sim.a lib/libcvm_core.a lib/libcvm_hal.a | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(FP_LIBS) $(LDLIBS) -o $@

bin/cvm: build/make/vm.o build/make/sim.o build/make/replay.o lib/libcvm_sim.a lib/libcvm_core.a lib/libcvm_hal.a | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(FP_LIBS) $(LDLIBS) -o $@

build/make/link.o: src/objects.h
bin/cvmld: build/make/link.o
bin/cvmpp: build/make/pp.o
bin/cvmscan: build/make/scan.o
bin/cvmparse: build/make/parse.o
lib/libcvm_ir.a: build/make/ir.o build/make/opt.o | lib
	$(AR) rcs $@ $^
bin/cvmgen: build/make/gen.o lib/libcvm_ir.a
bin/cvmbasic: build/make/basic.o lib/libcvm_ir.a
$(TOOLS): | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bin/cvmcc: | $(TOOLS)
bin/cvmcc-llvm: | bin/backend bin/clang
bin/cvmcc bin/cvmar bin/cvmcc-llvm: bin/%: src/%.sh | bin build/make
	cp $< $@
	chmod +x $@

llvm: bin/cvm bin/cvmcc-llvm bin/backend bin/clang

build/make/backend.o: src/backend.cpp src/isa.h $(HEADERS) | build/make
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $$($(LLVM_CONFIG) --cxxflags) -std=c++17 -c $< -o $@

bin/backend: build/make/backend.o | bin
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $< -o $@ $$($(LLVM_CONFIG) --ldflags --libs core irreader --system-libs)

bin/clang: | bin
	ln -sf "$$($(LLVM_CONFIG) --bindir)/clang" $@

check: test

test: all
	CC="$(CC)" sh tests/pipeline.sh

compare: test
	python3 tests/test.py

clean:
	rm -rf bin lib build temp

.PHONY: benchmark bench
benchmark: all bin/cvmbench
	sh benchmarks/run.sh

bench: benchmark

build/make/runner.o: benchmarks/runner.c $(HEADERS) $(HAL_HEADERS) | build/make
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -std=c89 -pedantic-errors -c $< -o $@

bin/cvmbench: build/make/runner.o lib/libcvm_core.a lib/libcvm_hal.a | bin
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(FP_LIBS) $(LDLIBS) -o $@

.PHONY: benchmark-python
benchmark-python: all bin/cvmbench
	python3 benchmarks/compare_python.py

lib/libm.cva: src/runtime/errno.c scripts/math-library $(wildcard libraries/math/*.[ch] include/*.h) bin/cvmcc bin/cvmar $(TOOLS) | lib
	sh scripts/math-library

lib/libfixed.cva lib/libfixed_hal.cva: scripts/fixed-library $(wildcard libraries/fixed/*.[ch] include/*.h) bin/cvmcc bin/cvmar $(TOOLS) | lib
	sh scripts/fixed-library $(patsubst lib/lib%.cva,%,$@)

lib/libguest.cva: scripts/guest-library $(wildcard src/runtime/*.c include/*.h) bin/cvmcc bin/cvmar $(TOOLS) | lib
	CVM_FLOAT=$(CVM_FLOAT) sh scripts/guest-library

lib/libperipherals.cva: libraries/tmp102/tmp102.c include/sensors/tmp102.h scripts/peripheral-library include/cvm_version.h include/cvm_libraries.h libraries/emc2101/emc2101.c libraries/peripherals_version.c libraries/ssd1306/ssd1306.c include/displays/ssd1306.h \
  libraries/ssd1306/graphics.c libraries/ssd1306/fonts.h include/displays/graphics.h include/sensors/emc2101.h include/hal/i2c.h include/cvm_stream.h include/cvm_devices.h bin/cvmcc bin/cvmar $(TOOLS) | lib
	sh scripts/peripheral-library

STUDIO_MODULES = $(filter-out src/studio_build.py,$(wildcard src/studio_*.py))
bin/cvmstudio: src/cvmstudio.py $(patsubst src/%,bin/%,$(STUDIO_MODULES)) bin/cvmproject.py | bin
	cp $< $@
	chmod +x $@

bin/%.py: src/%.py | bin
	cp $< $@

bin/cvmpack: src/cvmpack.py bin/cvmproject.py bin/studio_sdk.py bin/studio_version.py | bin
	cp $< $@
	chmod +x $@

bin/cvmlab: src/cvmlab.py bin/cvmproject.py bin/studio_sdk.py bin/studio_version.py | bin
	cp $< $@
	chmod +x $@

.PHONY: benchmark-fixed
benchmark-fixed: all bin/cvmbench
	sh benchmarks/run-fixed.sh

.PHONY: benchmark-numeric
benchmark-numeric: all bin/cvmbench
	python3 benchmarks/compare_numeric.py
build/make/basic.o: $(wildcard src/basic/*.h)

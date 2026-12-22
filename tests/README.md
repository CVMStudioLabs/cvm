# Running the VM tests

From the repository root, run `scripts/setup release`. In the project
shell, use `build check` to build the tools and test programs and run
CTest. `build test` does the same. Use `ctest` to rerun without rebuilding.

A plain `build` skips test executables. For a filtered run, use
`build test-binaries` in the project shell, then run `ctest -L unit`
or another selection from the build directory. The examples below
use the repository root as the working directory.

For CMake versions before 3.20, run `ctest` from inside `build/` without
`--test-dir build`. The core tests require no installed testing framework, Python, LLVM or hardware. These are host tests of the CVM1 and CVM2 targets. The compiler driver
uses a POSIX shell and the usual Unix utilities.

| Label | Scope |
| --- | --- |
| cmake | Isolated configure checks for optional and required dependencies, skipped counts, strict mode and firmware preflight. Run with `ctest --test-dir build -L cmake`. See [configuration summary](../docs/build.md#read-the-configuration-summary). |
| unit | 192 direct interpreter tests with independently encoded bytecode |
| step | The same 192 fixtures run one instruction at a time, including repeated terminal steps |
| debugger | Stepping fixtures, a comparison with continuous execution and [scripted sessions](debug/check.sh) and [simulator inspection and event watches](hal/debugger.sh) |
| events | [FIFO and guest buffer fixtures](unit/events.c), [injection, timing and isolation](hal/events.sh) |
| board | [Board registration](unit/board.c), [profile tests](hal/boards.sh) and [VM isolation](hal/isolation.c) |
| simulation | [Transfer errors, local and remote watches, GPIO, event replay, OLED snapshots and reset](simulation/check.sh) |
| catalog | [Optional Python 3.8+ launcher validation and example builds](simulation/catalog.py) |
| peripheral | [I²C model callbacks](peripherals/bus.c), guest driver, debugger injection and Feather profile |
| hal | [Console and driver fixtures](unit/hal.c) and [hosted console routes](hal/check.sh) |
| host | [Native and MMIO fixtures](unit/host.c), [target and simulator tests](host/check.sh) |
| alu | Integer operations, comparisons, shifts, wrapping and arithmetic traps |
| control | Branches, register isolation, argument handling, calls, returns and resource limits |
| memory | Widths, byte order, unaligned accesses, overlapping copies, fills and bounds |
| compact | CVM2 decoding, wide operands, immediate traps, fused branches and calls |
| image | CVM1 header, wire encoding, truncation, entry and opcode validation |
| io | Callback context, EOF, failed writes and string bounds |
| functional | 56 compiled examples at three optimization levels and one embedded host test |
| trap | Seven faulty programs at three levels checked for the exact runtime error and status 125 |
| options | Driver options, header precedence, macro definitions, optimizer behavior and profiling |
| O0, O1, O2 | Select a guest optimization level. The unsuffixed cases exercise the default O2. |
| diagnostic | Four unsupported or invalid inputs checked for compiler rejection |
| recovery | 19 parser checks for independent diagnostics, locations, partial trees and limits |

```sh
ctest --test-dir build -N
ctest --test-dir build -L unit
ctest --test-dir build -L host
ctest --test-dir build -L hal
ctest --test-dir build -L debugger
ctest --test-dir build -L functional
ctest --test-dir build -L recovery
ctest --test-dir build -L options
ctest --test-dir build -R '^unit\.memory\.copy_backward$' -V
ctest --test-dir build -R '^functional\.pointer_stride$' -V
ctest --test-dir build --rerun-failed --output-on-failure
```

Each program has a private directory under `build/tests/runs/`. Its image and
input remain available after the test. For example, inspect the standalone
[pointer example](../examples/vm/pointer_stride.c) and run it again with

```sh
bin/cvm build/tests/runs/functional.pointer_stride/program.cvm
echo "$?"   # 13
```

To build an example manually with the same tools, run

```sh
bin/cvmcc examples/vm/local_string.c -o build/example.cvm
bin/cvm build/example.cvm
```

## Adding a case

For an interpreter test, add a top-level `CASE(lowercase_name)` to a group
in [unit](unit). The CMake dispatcher also recognizes ALU and ERROR_CASE
records. Keep the macro name at column one. The fixture supplies a CVM1
header with entry index 1 and a reserved instruction at 0. Emit ENTER before
the body. RESULT compares the full 32-bit word. TRAP checks the entire error
string. Each CTest invocation starts a fresh process.

For a functional test, place a standalone C89 program in
[examples/vm](../examples/vm) and add `program(name exit_code)` to
[CMakeLists.txt](CMakeLists.txt). Optional INPUT and OUTPUT include exact
newlines. The hosted runner returns the low byte, so compare wide results in
the C program itself. A program returning 125 succeeds only when stderr is
empty. TRAP and REJECT cases live in separate folders. Run trap programs
only on the VM, since their C behavior may be undefined on a native host.

Recovery fixtures live in [recovery](recovery). Keep their whitespace intact.
Each .err file checks the complete ordered diagnostics for its .c input,
including line numbers and columns. The shell runner also verifies that an
unsuccessful compilation preserves a previous image. Add case names to the
recovery loop in CMakeLists.txt.

## Optional coverage check with GCC

Start with a fresh directory for each measurement to avoid accumulated counts.

```sh
CC=gcc cmake -S . -B build/coverage -DCMAKE_C_FLAGS="--coverage -O0"
cmake --build build/coverage -j --target check
(cd build/coverage && gcov -b CMakeFiles/cvm_core.dir/src/core.c.gcno)
```

Coverage here measures the interpreter in src/core.c. It cannot establish
compiler conformance or correctness on a particular embedded processor.

## Compare with host compilers

During configuration CMake looks for GCC and Clang independently. Each
available compiler gets one CTest case per portable input in the
`differential` group. Run `build test-binaries` then
`ctest -L differential --output-on-failure` inside the project shell.
Each case compares exit status, stdout and stderr against CVM at all
three optimization levels. Each run opens the same input from the start.
The default is immediate EOF. For programs that read stdin, supply a finite
fixture in `tests/differential.sh`. The switch example reads `abcabz` and a
newline to exercise break, continue and the default branch.

Only include programs with defined behavior
and results independent of host pointer size and signed char defaults.
The samples use 32-bit int arithmetic. VM-only traps belong in the trap suite.

## Continuous integration

The GitHub Actions matrix runs `scripts/ci MODE` in a fresh checkout per
job. Choose gcc, clang, sanitize, linux32, coverage or arm. The Linux
32-bit job needs GCC multilib. The ARM job cross-compiles the interpreter
variants as freestanding Cortex-M4 objects. It does not exercise a board.
The sanitizer run uses ASan and UBSan with leak detection disabled for
the process-lifetime compiler trees. The coverage job uploads gcov line
and branch reports for the normal VM interpreter in build/coverage.

## Studio

Run `ctest --test-dir build -L studio --output-on-failure` with Python 3.8+
available at configure time. The session tests use disposable project
copies. Project creation runs without importing Tk.

### Tk desktop

With Tk, xvfb-run and xauth on Linux, `studio.desktop` exercises the Tk
interface under a virtual display. The desktop CI matrix also installs
into a directory with spaces and runs `python tests/studio/desktop.py "build/Studio SDK/bin"`
on Windows, macOS and Linux. Run the same command from a desktop or
prefix it with `xvfb-run -a` on headless Linux. This covers all starter
programs, debug records, variable and sensor edits, events, LED and OLED
state, stopping, compile errors and recovery. It requires no physical board.

Studio also exercises project file operations, external JSON changes,
all five local targets, Debug and Release artifacts, per-project settings,
file switching, theme validation and the same program input under Run and Debug.
The settings tests redirect the home or defaults path to a temporary directory.
They check independent defaults, local overrides and restoration of the
user theme when switching projects.

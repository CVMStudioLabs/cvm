# Running the VM tests

From the project root, use a separate CMake build directory. The existing
Make build uses `build/` and can coexist with this one.

```sh
cmake -S . -B out
cmake --build out -j
ctest --test-dir out -j 4 --output-on-failure
```

For CMake versions before 3.20, run `ctest` from inside `out/` without
`--test-dir out`. No installed testing framework, Python, LLVM or hardware
is required. These are host tests of the CVM1 target. The compiler driver
uses a POSIX shell and the usual Unix utilities.

| Label | Scope |
| --- | --- |
| unit | 120 direct interpreter tests with independently encoded bytecode |
| alu | Integer operations, comparisons, shifts, wrapping and arithmetic traps |
| control | Branches, register isolation, argument handling, calls, returns and resource limits |
| memory | Widths, byte order, unaligned accesses, overlapping copies, fills and bounds |
| image | CVM1 header, wire encoding, truncation, entry and opcode validation |
| io | Callback context, EOF, failed writes and string bounds |
| functional | 50 tests including compiled C programs and a small embedded host |
| trap | Six deliberately faulty C programs checked for the exact runtime error and status 125 |
| diagnostic | Four unsupported or invalid inputs checked for compiler rejection |
| recovery | 19 parser checks for independent diagnostics, locations, partial trees and limits |

```sh
ctest --test-dir out -N
ctest --test-dir out -L unit
ctest --test-dir out -L functional
ctest --test-dir out -L recovery
ctest --test-dir out -R '^unit\.memory\.copy_backward$' -V
ctest --test-dir out -R '^functional\.pointer_stride$' -V
ctest --test-dir out --rerun-failed --output-on-failure
```

Each program has a private directory under `out/tests/runs/`. Its image and
input remain available after the test. For example, inspect the standalone
[pointer example](../examples/vm/pointer_stride.c) and run it again with

```sh
out/cvm out/tests/runs/functional.pointer_stride/program.cvm
echo "$?"   # 13
```

The driver uses the freshly built tools from CVM_BINDIR. To build an example
manually using CMake's binaries, run

```sh
CVM_BINDIR="$PWD/out" ./cvmcc examples/vm/local_string.c -o out/example.cvm
out/cvm out/example.cvm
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
CC=gcc cmake -S . -B out/coverage -DCMAKE_C_FLAGS="--coverage -O0"
cmake --build out/coverage -j
ctest --test-dir out/coverage --output-on-failure
(cd out/coverage && gcov -b CMakeFiles/cvm_core.dir/src/core.c.gcno)
```

Coverage here measures the interpreter in src/core.c. It cannot establish
compiler conformance or correctness on a particular embedded processor.

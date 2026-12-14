# CVM short user guide

Run these commands from the repository root on a POSIX host. You need a C89
compiler, Make, a shell and common Unix utilities including `mktemp`. The
default build has no LLVM dependency.

## Build and run

```sh
make
bin/cvmcc examples/vm/local_string.c -o build/example.cvm
bin/cvm build/example.cvm
```

The [example](../examples/vm/local_string.c) changes the first character of
`"cat"` and prints `bat`. To try your own program, give it an `int main(void)`
entry point and an explicit return value. Check the [compiler reference](compiler.md)
before using library functions or floating-point types.

## Build directories

| Directory | Contents |
| --- | --- |
| `bin/` | The driver, compiler stages, linker, VM and any CMake test executables |
| `lib/` | The static VM library, `libcvm_core.a` |
| `build/` | Object files, temporary compiler files, CMake configuration and test artifacts |

The default `make` creates all three directories. **`make clean` removes all
three, including any files you saved in them.** Keep source files elsewhere.
CMake's clean target removes `bin/` and `lib/` and retains its configuration
in `build/`. Clean before switching build systems or configurations since
they share output paths.

## Link multiple files

The [counter example](../examples/counter) shares a global variable and a
function between two source files. Build and run both in one command sequence.

```sh
bin/cvmcc examples/counter/main.c examples/counter/counter.c -o build/counter.cvm
bin/cvm build/counter.cvm
```

Expect `counter ok`. To rebuild just one file after a change, keep the object
files and link them separately.

```sh
bin/cvmcc -c examples/counter/main.c -o build/main.cvo
bin/cvmcc -c examples/counter/counter.c -o build/counter.cvo
bin/cvmcc build/main.cvo build/counter.cvo -o build/linked.cvm
bin/cvm build/linked.cvm
```

The driver accepts a mix of `.c` and `.cvo` files when linking. Put `-o` and
the output path last. To call the linker directly, use
`bin/cvmld build/main.cvo build/counter.cvo > build/linked.cvm`.

## Inspect a compilation

Each stop option takes a single source file. The example below saves the
preprocessed C, syntax tree and relocatable object, respectively.

```sh
bin/cvmcc -E examples/primes.c -o build/primes.i
bin/cvmcc -S examples/primes.c -o build/primes.tree
bin/cvmcc -c examples/primes.c -o build/primes.cvo
```

If the driver fails, read stderr before running an older image at the same
path. The driver copies its output only after all requested stages succeed.
The parser reports up to 20 syntax errors per file by default. Set
`CVM_MAX_ERRORS=5` to lower that limit.

The hosted VM returns the low byte of the program's result. A VM trap prints
a diagnostic on stderr and returns 125. A program can also return 125
normally, so check stderr to distinguish the two.

## Test the tools

`make test` runs the shell smoke tests. `make compare` also requires Python 3
and compares selected programs against the host compiler. For the full
[CTest suite](../tests/README.md), use CMake from the project root.

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build -j 4 --output-on-failure
```

Both build systems put the tools in the same place.

```sh
bin/cvmcc examples/primes.c -o build/primes.cvm
bin/cvm build/primes.cvm
```

For a device without a filesystem, see [Embedding the VM](vm.md#embedding-the-vm).

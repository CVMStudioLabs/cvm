# CVM short user guide

[Build the whole suite from source](build.md) covers dependencies, downloads,
folder layout and launch commands for Linux, macOS and Windows.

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
for the supported language subset. For [floating point](floating-point.md),
check `bin/cvm --float-support` and try `bin/cvmcc examples/float/hypotenuse.c
-lm -lguest -o build/length.cvm`. Running `bin/cvm build/length.cvm`
prints `Length = 5.00`.

## Build directories

| Directory | Contents |
| --- | --- |
| `bin/` | The driver, compiler stages, linker, VM and any CMake test executables |
| `lib/` | Native libraries `libcvm_core.a`, `libcvm_hal.a`, `libcvm_sim.a` and guest archives `libguest.cva`, `libperipherals.cva`, `libm.cva`, `libfixed.cva`, `libfixed_hal.cva` |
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

The driver accepts a mix of `.c` and `.cvo` files in the specified order.
Options can appear before or after the inputs. To call the linker directly, use
`bin/cvmld build/main.cvo build/counter.cvo > build/linked.cvm`.

### Find an unresolved reference

Linking only `build/main.cvo` from the counter example omits the module
that provides `advance`. The linker reports the call site even without
`-g`. Run the two-object link above to supply the missing definition.

```text
examples/counter/main.c:10:9: error: undefined symbol: advance. Check sources and libraries.
```

A duplicate symbol reports the second definition and a note at the first.
See [linker diagnostics](compiler.md#linker-diagnostics) for the record format.
Objects and archives can retain source paths. For distribution, build each
member with `-fno-link-locations` and omit `-g`, which independently
embeds debug paths. The packaged SDK libraries use this policy.

## Compiler options

Run `bin/cvmcc --help` for the complete option list. Options with values accept
joined or separate arguments, such as `-Iinclude` and `-I include`.

| Option | Effect |
| --- | --- |
| `-o FILE` | Write the result to FILE. Use `-o -` for stdout. The linked default is `a.cvm` in the current directory. |
| `-I DIR` | Add a header search directory. Repeat to search directories in order. |
| `-nostdinc` | Skip the built-in CVM include directory. |
| `-D NAME[=VALUE]`, `-U NAME` | Define or undefine an object macro. A definition without a value means 1. |
| `-mcvm2`, `-mcvm1` | Choose compact CVM2 (default) or legacy CVM1. Use `-mcvm1` for every compile and link step when targeting an older interpreter. |
| `-g` | Create a .cvmd source map. Defaults to `-O0` and also accepts `-O1`. |
| `-MD`, `-MMD`, `-MF FILE` | With `-c`, write Make prerequisites to a sibling .d file or FILE. MMD excludes bundled headers. |
| `-Wall`, `-Wshadow`, `-Werror` | Wall currently enables shadow warnings only. Werror makes enabled warnings fatal during code generation. |
| `-O0`, `-O1`, `-O2` | Select baseline, temporary optimization or additional register promotion. The default is `-O2`. |
| `-E`, `-S`, `-c` | Stop after preprocessing, parsing or object generation. Defaults are stdout, a sibling .tree file or a sibling .cvo file. |
| `-fsyntax-only` | Check preprocessing and syntax only. A successful parse does not guarantee code generation. |
| `-std=c89`, `-std=c90`, `-ansi` | Select the supported ANSI C dialect. |
| `-fno-link-locations` | Omit linker source positions from newly compiled objects. |
| `-v`, `--help` | Print stage commands on stderr or show usage. |

For example, this command finds config.h in the first supplied directory.

```sh
bin/cvmcc -I tests/options/first -I tests/options/second tests/options/search.c -o build/search.cvm
bin/cvmcc -DENABLED -D 'BASE=6 * 7' tests/options/macros.c -o build/macros.cvm
```

For an incremental build, run `bin/cvmcc -c -MMD -Wall -Werror examples/counter/main.c -o build/main.cvo`.
Add `-include build/main.d` to a GNU Make file with a rule for that object.
The dependency list follows the headers actually opened during preprocessing.

## Libraries and standalone applications

Build a guest archive from individual relocatable objects. The example
uses a function that calls another archive member and returns 42.

```sh
bin/cvmcc -c tests/library/inc.c -o build/inc.cvo
bin/cvmcc -c tests/library/add.c -o build/add.cvo
bin/cvmar build/libcalc.cva build/inc.cvo build/add.cvo
bin/cvmcc tests/library/main.c -L build -l calc --gc-sections -Map build/app.map -o build/app.cvm
bin/cvm build/app.cvm
echo $?
bin/cvmcc --standalone tests/library/main.c -Lbuild -lcalc -o build/app
build/app
echo $?
```

The driver searches each `-L` directory in order, then the installation's
`lib/`. You can pass an archive path directly. Guest archives contain a
`CVA1` line followed by complete textual objects. Rebuild the archive when
members change. Native host libraries such as `libcvm_core.a` cannot supply
guest functions. The linker starts with explicit objects and main, adding
members until all dependencies have been followed. By default it keeps
whole selected objects. Use `--gc-sections` to retain reachable functions
and data, and `-Map FILE` to inspect the result. Compile members and link
with `-g` for source debugging.

In Studio, open a Desktop VM project and choose **Build → Build standalone executable…**.
See [standalone desktop executables](studio.md#standalone-desktop-executables) for C and BASIC.

For deployment to a compatible host, `--standalone` copies the native runner,
then appends the image and a 24-byte trailer containing `CVMAPP01`, the
image length and its FNV-1a checksum in eight hex digits each. This checks
for accidental corruption. Run the file without arguments. On systems
without Linux procfs use an explicit path. Keep a separate debug image for
cvmdbg. The executable requires the same OS and native ABI as the runner.
For microcontrollers embed the portable image with the target VM and HAL.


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

## Run the simulation lab

Open [CVM Studio](studio.md) with `bin/cvmstudio`. See [desktop setup](studio.md#desktop-setup) for
Windows, Linux and macOS.
For the command line, run `bin/cvmlab show thermometer` or `bin/cvmlab debug thermometer`.
See the [lab guide](simulation.md) for direct C tool commands without Python.

## Choose a runtime target

The default `--target vm` runs without device bindings. Choose `--target sim`
to run the same image with simulated peripherals. Both `cvm` and `cvmdbg`
also accept `--target sim-esp32p4`, `--target sim-feather`, `--target sim-f446re` and `--target sim-pico2` for the
[board example](hal.md#board-profiles). See the [temperature example](peripherals.md) for `-lperipherals` and `--tmp102`.

```sh
bin/cvmcc examples/vm/gpio.c -o build/gpio.cvm
bin/cvm --target sim build/gpio.cvm
bin/cvmdbg --target sim build/gpio.cvm
```

The [host interface guide](host-interface.md) describes the device model,
guest headers and C89 embedding API.

To try a native event without hardware, follow the
[debugger walkthrough](debugger.md#inject-and-inspect-events).

### Choose a console

Both runners default to `--console stdio`. Use `--target sim --console uart`
to exercise the UART driver with the same terminal streams.

```sh
bin/cvmcc examples/hal/console.c -o build/console.cvm
printf 'hello\n' | bin/cvm --target sim --console uart build/console.cvm
```

The [HAL guide](hal.md) covers the console adapters and driver registration.

## Debug a program

```sh
bin/cvmcc -g tests/traps/divide_zero.c -o build/div.cvm
bin/cvmdbg build/div.cvm
```

Enter `continue` to reach the trap, then `regs` and `bt` to inspect the
registers and callers. Type `quit` to exit. The [debugger guide](debugger.md)
covers stepping, breakpoints, memory watches, the optional `--tui` console
view and remote sessions with `bin/cvmagent`.

## Measure a program

```sh
bin/cvmcc -O2 examples/primes.c -o build/primes.cvm
bin/cvm --profile build/primes.cvm 2> build/primes.profile
make benchmark
make benchmark-python  # compare C, BASIC and Python 3 at each optimization level
```

Use `--profile-pc` for instruction-index counts. The [benchmark suite](benchmarks.md)
compares all three optimization levels using the normal interpreter for timings.

## Test the tools

`make test` runs the shell smoke tests. `make compare` also requires Python 3
and compares selected programs against the host compiler. For the full
[CTest suite](../tests/README.md), run `scripts/setup release` from the
project root. In the project shell, `build` skips test executables.
Use `build test` or `build check` to prepare the tools and tests and run CTest.
Run `ctest` in the build directory to rerun without rebuilding.

Both build systems put the tools in the same place.

```sh
bin/cvmcc examples/primes.c -o build/primes.cvm
bin/cvm build/primes.cvm
```

For a device without a filesystem, see [Embedding the VM](vm.md#embedding-the-vm).

## Install and build the HTML documentation

Run `scripts/setup release` from the repository root. In the project shell,
`build test` builds all prerequisites and runs the suite, including on the
first invocation. The raw CMake test target still only invokes CTest.
`build docs` generates `doc/out/html/index.html` with Doxygen. Supply
`docs/Doxyfile` to customize the site. Paths are relative to the repository
root and the build fixes the HTML destination. Use `showdocs` for a preview.

Exit the shell and run `scripts/install "$HOME/opt/cvm"`. Add its bin
directory to PATH. The installed driver uses TMPDIR or /tmp for temporary
files. Guest headers live under share/cvm/include and native applications
include cvm/cvm.h or cvm/hal/hal.h under the prefix's include directory.
Only production tools and libraries are installed. Existing build trees
retain their configured prefix, so pass an explicit prefix when in doubt.

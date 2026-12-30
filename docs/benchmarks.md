# VM benchmarks

## Running the suite

From the project root, choose either Make or CMake. The VM suite needs the
normal C89 build tools and shell. The optional Python comparison needs
Python 3.7 or later and uses only its standard library.

```sh
make benchmark
make benchmark-python
```

For CMake, build the host interpreter in release mode.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target benchmark
cmake --build build --target benchmark-python
```

Use the same host compiler and build flags when comparing interpreter changes.
Make and CMake share output paths, so use a clean build when changing flags.

The [suite](../benchmarks/run.sh) compiles each guest at `-O0`, `-O1` and `-O2` and
keeps its image in `build/benchmarks/`. These switches control guest bytecode.
The host compiler's own flags separately control how the interpreter is built.

| Workload | What it exercises | Expected return word |
| --- | --- | ---: |
| [arithmetic](../benchmarks/arithmetic.c) | 500,000 unsigned multiply/add steps | 3544800801 |
| [array](../benchmarks/array.c) | 250,000 updates and reads of a 256-word circular buffer | 3908553713 |
| [matrix](../benchmarks/matrix.c) | 500 passes of 16 by 16 row-major updates | 480960000 |
| [widths](../benchmarks/widths.c) | 150,000 volatile byte and signed short store/load pairs | 4240633616 |
| [recursion](../benchmarks/recursion.c) | Recursive Fibonacci of 28, including frame allocation | 317811 |
| [registers](../benchmarks/registers.c) | 250,000 multiply-add steps with a changing multiplier | 474782400 |
| [calls](../benchmarks/calls.c) | 20,000 recursive sums of 1 through 16 | 2720000 |
| [branches](../benchmarks/branches.c) | 250,000 three-way range decisions | 987154 |
| [gcd](../benchmarks/gcd.c) | 40,000 variable-length Euclidean remainder loops | 428602 |
| [nested](../benchmarks/nested.c) | 30,000 calls combining results from two other routines | 900060000 |
| [blockcopy](../benchmarks/blockcopy.c) | 20,000 structure assignments of 1 KiB each | 199990000 |
| [blockfill](../benchmarks/blockfill.c) | 20,000 zero initializations of a 1 KiB local array | 200010000 |

## Physical Pico 2

### Compare the saved runs without hardware

From the repository root in a checkout containing the [Hazard3 update](https://github.com/CVMStudioLabs/cvm/commit/18722207406a41661aebb1574daf83fbf58180ff),
run the following with Python 3. No board, SDK or compiled tools are needed.

```sh
python3 benchmarks/compare_pico2.py benchmarks/results/hazard3-before.txt benchmarks/results/hazard3-after.txt
```

These are **two Hazard3 firmware builds**. Expect 22 rows, including
7,672 to 5,610 ms for each recursion case (+26.9% time saved).
The [article's combined table](https://cvmstudio.org/assets/pico2-o2.txt)
instead pairs Arm with the original Hazard3 build. It is for reading
or importing into a spreadsheet. The comparator needs two unedited
runner logs, each beginning with a CVM monitor identity line followed
by the column names, optimization level per row, samples and guest hashes.
Keep the two logs separate. A positive percentage means the second run
took less time. The comparator matches workload, language, level and
image hash and verifies the medians. Check the intended CPUs yourself.

### Record a new Arm and Hazard3 pair

Studio v0.1.17 includes both monitors. Use the matching source checkout
for the Python benchmark scripts and desktop tools. The saved timings
come from earlier builds. For the original article use
[the tested source](https://github.com/CVMStudioLabs/cvm/tree/bed3f2becee060431f5ad52adc5209750a7952de)
for both builds and run the comparator from a newer checkout. For a new
comparison use one current revision throughout. Record the revision,
toolchains, clock and build configuration alongside the logs.

Build the desktop tools, guest library and [both monitors](pico2.md#choose-a-processor).
Back up the board before replacing firmware. Install Hazard3 first.
Save Interactive work, stop active applications and close Studio and
serial terminals. The runner replaces the RAM image and leaves installed
applications and the startup selection alone. Run from the source root.
Substitute your port and use fresh filenames to preserve previous runs.
Check that `info` reports Hazard3 before timing.

```sh
bin/cvmctl --port /dev/ttyACM0 info
python3 benchmarks/pico2.py --port /dev/ttyACM0 --cpu Hazard3 --level 2 > hazard3-o2.txt
```

Install the Cortex-M33 monitor. Recheck the port after reconnecting,
stop any startup application and confirm Cortex-M33. Compare only after
both commands that capture logs have completed successfully.

```sh
bin/cvmctl --port /dev/ttyACM0 info
python3 benchmarks/pico2.py --port /dev/ttyACM0 --cpu Cortex-M33 --level 2 > arm-o2.txt
python3 benchmarks/compare_pico2.py arm-o2.txt hazard3-o2.txt
```

Here a positive percentage favors Hazard3. For a short check, add
`--workload gcd` to **both** capture commands.
Use `--workload` or `--level` repeatedly to select cases. The default runs
all twelve C and ten BASIC workloads at O2 and O0. Level 1 is optional.
Allow several minutes. The first run of each image warms up the board.
The median excludes that run and uses three more runs by default
(`--trials N`). The report includes every sample in milliseconds.

The [runner](../benchmarks/pico2.py) wraps the existing guest entry point
with two board clock reads. The interval includes the function call,
monitor scheduling and USB servicing during execution. It excludes
compilation, image upload, output formatting and the host's wait to read
the result. The host polls every 50 ms. Each trial stages a fresh RAM
image and checks the full unsigned 32-bit result, halt state, output and
dropped bytes. The directory listing must match before and after the run.
Timing uses millisecond resolution and measures the resident VM at work.
Desktop process CPU times and simulator virtual time use different clocks.

### Hazard3 recursion regression

On the same non-wireless Pico 2, optimized Fibonacci(28) took 5,835 ms
in the initial Hazard3 build. Adding the guest exit service fixed BASIC
array handling but the resulting firmware took 7,672 ms in both languages.
The exit service is never invoked during this computation. The linked
`execute` function moved 30 bytes in flash while its size stayed constant.
Both builds called newlib `memset` for the register clear in `ENTER`.
The C workload runs 1,028,475 ENTER instructions including the timing
wrapper. Even a small per-call cost accumulates.

The Hazard3 build now compiles only `src/core.c` with
`-fno-tree-loop-distribute-patterns`. GCC keeps the word stores inline.
The exit service, bounds checks, register initialization, guest ABI and
debugger are unchanged. The release build still has 292,796 bytes of BSS.
ELF text grew from 124,388 to 124,484 bytes. This change also affects code
placement. The measurements establish a remedy for this build, but do
not isolate the original timing change to one cache or alignment effect.
The pinned firmware CI checks that the instruction handler has no call
to memset. The rest of the firmware can use the routine normally.

The paired runs use SDK 2.2.0 and Raspberry Pi RISC-V GCC 16.1.0 with a
Release monitor. The baseline is commit `bed3f2b`. Each guest was built
at O2, staged in RAM and checked on every run. The [original log](../benchmarks/results/hazard3-before.txt)
and [updated log](../benchmarks/results/hazard3-after.txt) are the inputs
to the [offline comparison](#compare-the-saved-runs-without-hardware).
To repeat that experiment, use the Hazard3 capture command with each
firmware revision and a different filename for each. Keep the guest
toolchain fixed and pass the older log first. Hardware timing is informational.

| Workload | Language | Before (ms) | After (ms) | Time saved |
|---|---|---:|---:|---:|
| arithmetic | C | 2,517 | 2,524 | -0.3% |
| arithmetic | BASIC | 2,495 | 2,501 | -0.2% |
| recursion | C | 7,672 | 5,610 | +26.9% |
| recursion | BASIC | 7,672 | 5,610 | +26.9% |
| calls | C | 3,092 | 2,409 | +22.1% |
| calls | BASIC | 3,090 | 2,408 | +22.1% |
| blockcopy | C | 1,592 | 1,455 | +8.6% |
| blockfill | C | 942 | 942 | +0.0% |
| nested | C | 714 | 534 | +25.2% |
| nested | BASIC | 712 | 533 | +25.1% |

The sum of all 22 medians fell from 64,140 to 58,178 ms (9.3% less
elapsed time). That sum weights longer tests more heavily. The largest
relative increase was 0.30% on BASIC branches. Tiny differences
on one board do not establish a general performance difference.

## Comparing two interpreter builds

Before changing the interpreter, build the baseline in Release mode. Save
a copy of its runner outside the build tree. After changing the interpreter,
rebuild with the same host compiler and flags. From the project root run
the following commands, keeping the same shell open.

```sh
cmake --build build --target benchmark
saved=$(mktemp -d)
cp bin/cvmbench "$saved/baseline"
# Apply the interpreter changes here, then rebuild.
cmake --build build --target benchmark
python3 benchmarks/compare_vm.py --baseline "$saved/baseline"
python3 benchmarks/compare_vm.py --baseline "$saved/baseline" --workload recursion --trials 10
```

The optional Python script compiles each guest once per level and runs
both executables on that same image. Use a baseline that supports the
current bytecode format. Each executable checks the full result. The
script rejects differences in image size, executed instructions or peak
register, stack and frame usage. Six trials alternate which executable
runs first. The report compares the two medians of five-run medians.
Positive time saved means the candidate took less CPU time. Repeat small
differences on a quiet machine. Timing is never a CTest pass criterion.

The normal shell suite and comparison read [the same workload list](../benchmarks/workloads.txt).
The language comparison uses all entries except the two block operations.
On a native Unix test build with Python, run
`ctest --test-dir build -R '^benchmark[.]vm[.]' --output-on-failure`
to exercise the register loop, recursive sums, Fibonacci and both block workloads at all
three guest optimization levels.

## Reading the results

The [runner](../benchmarks/runner.c) loads the image once. It profiles one run, warms up
the normal interpreter and reports the median CPU time of five normal runs
using C89 `clock()`. Each timed call includes VM initialization and excludes
compilation, process startup, file loading, profiling and result checking.
Every call must return the expected 32-bit word. A trap or mismatch fails
the benchmark. The workloads require no host I/O.

| Column | Meaning |
| --- | --- |
| median_ms | Median CPU time per execution in milliseconds |
| bytes | Complete linked image size |
| instructions | Total instructions fetched during one profiled execution |
| regs | Peak live register words, including pending arguments |
| stack_B | Peak local stack bytes above initial data |
| frames | Peak saved call frames below main |

To repeat one measurement or inspect frequently executed instruction indices,
run these commands after the suite.

```sh
bin/cvmbench build/benchmarks/recursion-O2.cvm 317811
bin/cvm --profile-pc build/benchmarks/recursion-O2.cvm 2> build/recursion.profile
```

The second command returns 115, the low byte of 317811. See the
[profiler reference](vm.md#profiling). Use instruction counts and
memory peaks for repeatable comparisons. Timing varies by processor, compiler,
cache and system load. A lower register count alone need not reduce CPU time.

## Block memory measurements

Compare against the v0.1.16 runner using the two-build procedure above.
Each workload processes 20,000 blocks of 1,024 bytes. The copy exercises
structure assignment. The fill reads the first element before overwriting
it, so a missed zero initialization changes the result. These timings
include guest loop and verification work.

On Linux x86-64, Ryzen 9 5900X, GCC 15.3 Release, six alternating trials
pinned to one CPU gave these medians for guest `-O2`:

| Workload | v0.1.16 | Cached operands | CPU time saved |
| --- | ---: | ---: | ---: |
| blockcopy | 15.793 ms | 5.595 ms | 64.6% |
| blockfill | 13.418 ms | 1.240 ms | 90.8% |

At guest `-O0` and `-O1`, copy saved 59.6% and 61.4%, and fill saved
79.9% and 85.9%. Across all three levels the six earlier workloads
ranged from 2.1% slower to 0.7% faster. All profiles matched. Expect the
largest benefit in programs with substantial structure copies or array
initialization. No physical board timings were collected.

## Interpreter dispatch measurements

The original experiment moved secondary operand checks into their handlers
and gave ADD and MUL direct paths. On GCC, Fibonacci at guest `-O0` went
from 83.55 to 87.85 ms. Moving the checks alone took 76.68 ms. The guest
profile showed 1,028,456 SUB instructions, 514,228 ADD instructions and
no MUL. The new branches therefore also affected a frequent subtraction
path. Handling SUB directly as well brought that trial to 77.29 ms.
This isolates a useful remedy without assuming a particular host branch
predictor or code layout.

The following table compares the combined changes against the pre-change
interpreter (commit `4439b98`). Each value is the percentage of CPU time
saved on Linux x86-64, Ryzen 9 5900X, CMake Release, using six alternating
trials of the comparison script. Each pair of executables used the same
host compiler and CPU affinity. Guest optimization levels are independent
of the Release build.

| Workload | GCC 15.3 O0 | O1 | O2 | Clang 22.1 O0 | O1 | O2 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Arithmetic | 11.9 | 12.1 | 19.6 | 10.1 | 6.7 | 21.4 |
| Array | 14.3 | 13.5 | 21.6 | 10.2 | 9.9 | 25.3 |
| Widths | 7.2 | -2.4 | -0.9 | 3.1 | 1.9 | 4.2 |
| Recursion | 6.7 | 17.9 | 22.4 | 9.2 | 10.1 | 18.6 |
| Registers | 10.9 | 9.7 | 25.2 | 5.5 | 7.0 | 30.5 |
| Calls | 13.6 | 14.2 | 21.1 | 6.2 | 5.3 | 13.3 |

A twelve-trial GCC repeat on widths showed 0.5% more time at O1 and
effectively unchanged time at O2. Treat small differences cautiously.
All compared images retained their expected results, instruction counts
and peak resource counts.

For a size check, Clang 22.1 with `-Os -ffreestanding -std=c89` compiled
the continuous interpreter object for Cortex-M33 Thumb and RV32IMAC.
The text column from `size` grew by 156 and 86 bytes respectively.
These are object sizes. See [physical board measurements](#physical-pico-2) for the resident VM.

## Comparing with Python

The [language comparison](../benchmarks/compare_python.py) runs C and
BASIC on the same hosted VM, alongside Python on the host. Use the
`benchmark-python` target above for the complete suite. For a quick check
after building the tools, runner and guest library, use the following.

```sh
python3 benchmarks/compare_python.py --workload array --trials 1
ctest --test-dir build -R '^benchmark[.]languages[.]' --output-on-failure
```

Ten independent CTests check every mode without performance thresholds.
The compiler builds each guest image once in a temporary directory. Every
execution must return the same 32-bit result from
[workloads.txt](../benchmarks/workloads.txt), including warmups and Python
with assertions disabled. Block copy and fill remain VM-specific tests.

| Mode | Meaning |
| --- | --- |
| C and BASIC `-O0` | Guest optimization disabled |
| C and BASIC `-O1` | Shared intermediate code optimizations |
| C `-O2` | Also promote eligible local variables to registers |
| BASIC `-O2` | Promote eligible integers, shorten default FOR loops and use compact zero branches |
| Python normal and `-O` | Separate interpreter processes ignoring PYTHONOPTIMIZE. Python `-O` disables assertions and changes `__debug__`. Neither affects these kernels. |

Keep the host VM build constant. To study native compiler flags separately,
use the two-interpreter procedure above. These results describe the host
machine and do not predict Pico 2 timings.

Each trial rotates execution order. The default is five trials. Each Python
worker discards two warmups and reports the median of five timed calls using
`process_time_ns()`. Each guest uses the runner described above. Process
launch and compilation are outside the timers. The report gives the median
of those medians in milliseconds. Read the other columns as follows.

- `base/x` divides the same language variant's unoptimized time by this
  row's time. A value of 2 means this row took half the baseline CPU time.
- `Python/x` uses ordinary unwrapped Python as the reference for each
  workload. A ratio above 1 means this row was faster. A zero timer
  reading makes the affected ratio unavailable.
- `same_image` identifies an earlier optimization level that produced
  identical bytes in this language. Treat any timing difference as noise.

Both multiply-add sequences mask Python results to 32 bits on each step.
For array and widths, Python masks the final sum and `Py_wrap` masks each
update. BASIC uses MOD for nonnegative indexing and narrowing. Its array
accesses check each dimension. The guest library supplies the failure
diagnostic in every mode. C uses bit masks and volatile narrow stores in widths. BASIC
and Python reproduce those values with integer arithmetic. The workloads
check equivalent results while retaining these language-specific costs.

### Checked BASIC array indexing

Run `python3 benchmarks/compare_python.py --workload matrix` for nested
loops or choose `array` for a circular buffer. The matrix sums the updated
values of all 256 cells after each pass. Each pass adds the row and column
numbers, giving 3840 × (1 + ... + 500) = 480960000.

On a Linux Ryzen 9 5900X Release build, alternating old and new -O2
images for five groups on the same VM gave these medians. Valid accesses
now use BGEUI and take zero helper frames. The shared failure path still
links the guest library. Register counts rose slightly across the branches.

| Workload | Before ms | After ms | Before instructions | After instructions | Peak registers |
| --- | ---: | ---: | ---: | ---: | ---: |
| Array | 37.18 | 18.32 | 12,500,012 | 6,750,013 | 10 → 12 |
| Matrix | 31.12 | 13.27 | 10,427,513 | 4,795,513 | 14 → 18 |

### Direct BASIC calls

Run `python3 benchmarks/compare_python.py --workload nested` to measure
zero-, one- and two-argument calls together. Each iteration computes
`combine(twice(i), bias())`, giving 2 × i + 3. Compare `calls` for a
fixed-depth chain and `recursion` for branching Fibonacci. The nested
arithmetic has no side effects, so the result is independent of C
argument evaluation order.

Five alternating groups of the original and direct-call BASIC -O2 images
on the same desktop Release VM gave the following medians. The one-argument
case avoids both the address load and a separate PUSH. Frame depth stayed
at 17 for calls, 28 for recursion and one for nested calls.

| Workload | Before ms | After ms | Before instructions | After instructions | Peak registers |
| --- | ---: | ---: | ---: | ---: | ---: |
| Calls | 9.16 | 7.17 | 3,140,008 | 2,460,008 | 56 → 38 |
| Recursion | 25.01 | 17.87 | 7,713,429 | 5,656,515 | 114 → 85 |
| Nested | 1.84 | 1.54 | 660,007 | 540,007 | 9 → 8 |

### Sample language comparison

One Linux Release run on a Ryzen 9 5900X with GCC 15.3 and CPython
3.14.8 gave these CPU times in milliseconds over five trials. The last
two columns use the default Python kernel for each workload.

| Workload | C O0 | C O1 | C O2 | BASIC O0 | BASIC O1 | BASIC O2 | Python | Python -O |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| arithmetic | 30.43 | 19.20 | 6.32 | 49.08 | 42.23 | 6.63 | 31.07 | 31.48 |
| registers | 16.35 | 13.63 | 3.88 | 25.65 | 24.31 | 3.25 | 15.53 | 14.90 |
| array | 29.64 | 21.68 | 11.52 | 79.50 | 65.95 | 18.31 | 17.22 | 17.91 |
| matrix | 18.91 | 15.40 | 6.58 | 53.44 | 49.38 | 13.48 | 7.05 | 7.10 |
| widths | 20.78 | 16.45 | 9.99 | 22.34 | 19.75 | 3.68 | 7.95 | 8.06 |
| branches | 32.57 | 19.01 | 8.38 | 40.12 | 33.75 | 8.17 | 15.35 | 15.19 |
| gcd | 24.51 | 22.36 | 6.15 | 27.46 | 27.37 | 5.81 | 9.34 | 9.32 |
| calls | 22.94 | 16.04 | 7.31 | 24.46 | 20.56 | 7.46 | 9.10 | 9.10 |
| nested | 4.55 | 3.61 | 1.51 | 5.79 | 5.43 | 1.47 | 2.29 | 2.35 |
| recursion | 73.97 | 42.29 | 18.24 | 69.02 | 56.20 | 18.54 | 29.64 | 28.66 |

In this run BASIC -O2 was faster than BASIC -O1 in all ten cases.
Ordinary Python was faster on the two array tests. The widths result
includes volatile memory access only in C. The paired measurements above
isolate the compiler changes in separate runs. Small differences in CPU
time between runs can reflect host load.

## Historical C and Python measurements at guest -O2

On an x86-64 Ryzen 9 5900X with GCC 14.2.0, CMake Release and CPython 3.13.5,
the comparison produced these median CPU times in milliseconds.

| Workload | CVM2 | Python | Python/CVM | Python with per-step sum mask |
| --- | ---: | ---: | ---: | ---: |
| Arithmetic | 10.25 | 37.86 | 3.69 | — |
| Array | 19.38 | 22.41 | 1.16 | 27.33 |
| Widths | 12.51 | 12.22 | 0.98 | 16.35 |
| Recursion | 27.81 | 34.41 | 1.24 | — |

A separate run alternated the saved pre-change runner and images with the
new runner and images for five groups each, using `-O2` guests throughout.
The changes include the compiler optimizations and the new encoding.

| Workload | Previous ms | New ms | Previous bytes | New bytes | Previous instructions | New instructions |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Arithmetic | 19.28 | 10.25 | 368 | 112 | 7,000,011 | 2,500,005 |
| Array | 22.66 | 18.72 | 704 | 220 | 7,250,017 | 4,250,011 |
| Widths | 15.65 | 13.28 | 720 | 184 | 5,400,011 | 3,450,005 |
| Recursion | 51.98 | 27.53 | 496 | 92 | 15,426,856 | 5,656,515 |

For future comparisons, save the runner and images outside the build tree
before a clean build. To compare the two targets using today's compiler,
run the following after building the suite. Both targets benefit from
current register allocation, so this measures a different comparison from
the historical table.

```sh
for target in cvm1 cvm2; do
    bin/cvmcc -O2 -m"$target" benchmarks/recursion.c -o "build/$target.cvm"
    bin/cvmbench "build/$target.cvm" 317811
done
```

These host timings describe four short workloads. Measure again on the
intended embedded processor before budgeting CPU time.

## Fixed-point workloads

On a POSIX build run `make benchmark-fixed` or
`cmake --build build --target benchmark-fixed` after configuring CMake
for Release. No physical target, FPU, guest files, math library or Python
interpreter is required. The two C programs link only libfixed.cva. The
archive uses the SDK default optimization and the table varies the caller's
optimization level. Section collection is enabled.

* [fixed](../benchmarks/fixed.c) processes 2,000 signed sensor samples,
  calibrates each by multiplication and division, and applies a quarter-step
  low-pass filter. Expected unsigned checksum 2031868658.
* [fixed_math](../benchmarks/fixed_math.c) processes 200 angles with CORDIC
  sine and cosine, a two-word vector length, a logarithm and a product.
  Expected unsigned checksum 3622231510.

The script verifies each image against limits of 32 KiB guest RAM, 1,024
registers and 128 frames. cvmbench then runs with its regular host buffers,
checks the full return word and reports the median of five CPU timings.
The profile counts include the guest library. A checksum detects changes
in the computation. Accuracy is tested separately against independent
[reference vectors](fixed.md#validation). Timing on the development system
does not predict hardware performance.

Sample hosted Release run with the O2 caller, before any specialized VM
instructions or hardware acceleration:

| Program | Image bytes | Instructions | Peak register words | Peak local bytes | Peak frames |
| --- | ---: | ---: | ---: | ---: | ---: |
| fixed | 3,608 | 3,098,032 | 43 | 48 | 4 |
| fixed_math | 5,412 | 1,444,138 | 45 | 60 | 7 |

## Numeric comparison

Run the full comparison on a POSIX host with Python 3.8 or newer and the
normal build tools. Use either Make or a Release CMake build. No board or
third-party Python packages are required.

```sh
make benchmark-numeric
```

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target benchmark-numeric
```

For a shorter run after building, try
`python3 benchmarks/compare_numeric.py --workload sensor --trials 1`.
Choose addition, multiply, divide, lerp, sensor, math, circular, growth
or vector. The driver uses
the runtime's `--float-support` result to omit float and double when
CVM_FLOAT is disabled. With testing enabled, run `cmake --build build
--target test-binaries` followed by `ctest --test-dir build -L benchmark`
to check each workload separately. Tests check results without enforcing
a machine-dependent timing threshold.

### What the rows measure

* **fixed** uses the [portable Q16.16 library](fixed.md). **fixed_hal**
  links the same C program with `-lfixed_hal`. The native service uses
  integer operations and preserves rounding and overflow behavior.
* **inline** uses bounded integer shortcuts, including 3/2 for the constant
  1.5. This variant truncates sensor calculations and omits overflow
  checks. There is no comparable integer shortcut for the math sweep.
* **float** and **double** use the [floating services](floating-point.md).
  Float math wrappers call the double library and narrow the result.

[Arithmetic](../benchmarks/numeric/arithmetic.c) alternates 3 and 6 for
4,000 iterations, adding, multiplying or dividing by 1.5, or interpolating
one quarter of the way toward 6. Each iteration accumulates its answer.
The exact expected total is checked as a Q16.16 word. Timings include loop
control, accumulation and function calls.

The [sensor](../benchmarks/numeric/sensor.c) and
[math](../benchmarks/numeric/math.c) variants use the same input sequences
as the fixed-point workloads above. An untimed build writes the exact
little-endian representation of each result. The Python driver checks
every sample against a binary64 reference and calculates the expected
checksum for the timed build. Both fixed libraries must also match the
established checksums. The reported maximum absolute error is in output
units, before checksum quantization. For arithmetic, zero indicates the
exact total matched.

Three [function sweeps](../benchmarks/numeric/sweep.c) use 128 inputs
from -1 through 63/64, spaced 1/64 apart. Each output is checked separately
before timing. For a focused run use
`python3 benchmarks/compare_numeric.py --workload vector`.

| Workload | Results per input x | Fixed checksum |
| --- | --- | ---: |
| circular | sin, cos, tan, atan and atan2(1, x) in radians | 1427627387 |
| growth | exp(x), log and log10 of x + 1.5, and (x + 1.5) raised to 1.5 | 3575957187 |
| vector | sqrt(x + 1.5), length of (x, 1), descending range map, min, max and clamp | 3635222724 |

The vector sweep maps [-1, 1] to [3, -3] and uses bounds of ±0.25.
Floating versions use arithmetic and comparisons for range operations
and a square root of the sum of squares for length. All sweep times include
loop and checksum work. There is no inline variant of these three sweeps.

### Reading the report

All guests use `-O2 --gc-sections`. The driver verifies each image against
the same resource limits as benchmark-fixed. `cvmbench --numeric` binds
the numeric services and profiles and warms up the VM before timing.
Each trial takes nine CPU-time samples. Short runs repeat whole executions
in batches targeting at least 3.5 million guest instructions, capped at
1,024 runs per batch. Each execution checks the full 32-bit result.
The table reports milliseconds per execution, using the median of three
trial medians with reproducibly shuffled order. Speedup is the portable
fixed time divided by the row's time.

Image bytes, guest instructions, register words, stack bytes and frames
describe guest resource use. Timing includes native work. The guest
instruction count excludes native code, and image size excludes the
firmware needed to provide the services.

### Example desktop measurements

Release build on a Ryzen 9 5900X under Linux, pinned to one logical CPU.
Values are milliseconds per workload. Rerun on the intended target before
using these results to estimate a hardware budget.

| Workload | Portable fixed | HAL fixed | HAL speedup | Inline | Float | Double |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Addition | 1.434 | 0.887 | 1.62× | 0.360 | 0.605 | 1.020 |
| Multiplication | 3.729 | 0.915 | 4.08× | 0.333 | 0.599 | 1.027 |
| Division | 11.229 | 1.001 | 11.22× | 0.334 | 0.599 | 1.025 |
| Interpolation | 4.364 | 1.061 | 4.11× | 0.437 | 1.078 | 1.534 |
| Sensor filter | 16.318 | 1.909 | 8.55× | 0.288 | 1.161 | 1.437 |
| Math sweep | 7.803 | 0.256 | 30.48× | — | 0.390 | 0.349 |
| Circular | 4.932 | 0.178 | 27.71× | — | 0.334 | 0.269 |
| Growth | 6.118 | 0.160 | 38.24× | — | 0.284 | 0.240 |
| Vector | 3.553 | 0.257 | 13.82× | — | 0.306 | 0.335 |

The mixed math sweep produced the same checksum and maximum error
(0.0000215) with both fixed libraries. All three new fixed sweeps stayed
within half a Q16.16 step on these inputs. Float and double yielded smaller
errors. These measurements cover the sampled range only.

For a direct comparison with the earlier arithmetic-only HAL, the same
machine ran three alternating trials of the mixed math sweep using
revision `128a55f` and the extended HAL. Both used Release builds,
`-O2 --gc-sections`, `-lfixed_hal` and checksum 3622231510.

| HAL version | Median ms | Guest image bytes | Guest instructions | Peak stack bytes |
| --- | ---: | ---: | ---: | ---: |
| Arithmetic only | 5.787 | 4,600 | 1,079,773 | 60 |
| Arithmetic, math and vectors | 0.255 | 780 | 32,411 | 28 |

The extended HAL was 22.7× faster in the paired run. The portable baseline
in the larger table measures a different comparison. Moving these routines
into the HAL also increases native code size, so budget firmware space
separately on embedded targets.

For a firmware size estimate, Clang 22.1.8 compiled `src/hal/fixed.c`
at `-O2 -std=c89 -ffreestanding` for two 32-bit targets. GNU `size`
reported these text sizes for the relocatable objects, including
read-only data. Both data and BSS were zero. The objects had no undefined
helper symbols. Final firmware size depends on the linker and toolchain.

| Native target | Arithmetic only | Extended HAL | Increase |
| --- | ---: | ---: | ---: |
| Cortex-M33 Thumb, soft-float ABI | 1,276 B | 6,976 B | 5,700 B |
| RV32IMAC, ILP32 | 1,034 B | 5,666 B | 4,632 B |

These are cross-compilation measurements. No physical board timings are
included.

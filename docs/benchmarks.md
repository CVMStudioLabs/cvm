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
| [widths](../benchmarks/widths.c) | 150,000 volatile byte and signed short store/load pairs | 4240633616 |
| [recursion](../benchmarks/recursion.c) | Recursive Fibonacci of 28, including frame allocation | 317811 |
| [registers](../benchmarks/registers.c) | 250,000 multiply-add steps with a changing multiplier | 474782400 |
| [calls](../benchmarks/calls.c) | 20,000 recursive sums of 1 through 16 | 2720000 |
| [blockcopy](../benchmarks/blockcopy.c) | 20,000 structure assignments of 1 KiB each | 199990000 |
| [blockfill](../benchmarks/blockfill.c) | 20,000 zero initializations of a 1 KiB local array | 200010000 |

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
The Python language comparison retains its original four programs.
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
These are object sizes. Timing on a physical Pico 2 remains unmeasured.

## Comparing with Python

The [comparison script](../benchmarks/compare_python.py) builds each guest
at `-O2` and checks its full return word against the same expected value as
the Python function. After building the tools and `cvmbench`, you can also
run `python3 benchmarks/compare_python.py` directly from the project root.

Each Python group discards two warmups and takes the median of five calls
timed with `process_time_ns()`. Each CVM group invokes the runner described
above. The script rotates the order of the variants across five groups and
reports the median of the five group medians. A Python/CVM ratio above 1
means CVM took less CPU time. A ratio of 2 means it took half as long.

Python integers can grow beyond 32 bits. The arithmetic loop masks every
step. The ordinary array and widths loops mask the final sum, while the
`_wrap` variants mask the running sum every iteration. Python uses a list
for the buffer and computes the byte and short values with integer
operations. The C widths workload also performs volatile memory accesses.
These differences matter when interpreting a small timing gap.

## Sample measurements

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

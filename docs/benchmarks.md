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
Choose addition, multiply, divide, lerp, sensor or math. The driver uses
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
| Addition | 1.421 | 0.887 | 1.60× | 0.363 | 0.605 | 0.999 |
| Multiplication | 3.682 | 0.891 | 4.13× | 0.333 | 0.599 | 0.995 |
| Division | 11.037 | 0.998 | 11.06× | 0.332 | 0.600 | 0.989 |
| Interpolation | 4.430 | 0.998 | 4.44× | 0.438 | 1.081 | 1.520 |
| Sensor filter | 16.285 | 1.876 | 8.68× | 0.290 | 1.168 | 1.421 |
| Math sweep | 7.768 | 5.784 | 1.34× | — | 0.386 | 0.338 |

The sensor image shrank from 3,608 to 844 bytes with the HAL and peak
guest stack fell from 48 to 24 bytes. Both fixed builds had a maximum
sensor error of 0.0000234. The inline version reached 0.0000442. The math
sweep still computes trigonometry, vector length and much of the logarithm
in guest code, which limits the gain from accelerating its primitives.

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

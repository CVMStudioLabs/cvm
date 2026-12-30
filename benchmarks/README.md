# VM benchmarks

See the [benchmark guide](../docs/benchmarks.md) for build commands,
workload descriptions, measurement methods and the [C, BASIC and Python comparison](../docs/benchmarks.md#comparing-with-python)
at baseline and optimized settings.
Run [benchmark-numeric](../docs/benchmarks.md#numeric-comparison) for portable
fixed point, HAL fixed point, inline integers, float and double.

Use [compare_vm.py](../docs/benchmarks.md#comparing-two-interpreter-builds)
to compare two interpreter builds on identical bytecode at all three
optimization levels.

Use [pico2.py](../docs/benchmarks.md#physical-pico-2) with an explicit
processor and serial port to time C and BASIC in RAM on a physical Pico 2.

Compare matching Pico 2 logs with
[compare_pico2.py](../docs/benchmarks.md#hazard3-recursion-regression).
The recorded Hazard3 runs include warmups, individual trials, medians
and the bytecode hashes for C and BASIC.

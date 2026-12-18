# Floating point on CVM2

The desktop tools enable floating point by default. Try the [examples](../examples/float)
from the project root after a normal build.

```sh
bin/cvmcc examples/float/calls.c -o build/calls.cvm
bin/cvm --verify build/calls.cvm
bin/cvm build/calls.cvm
```

The example computes powers through a function pointer and returns zero on
success. Arithmetic needs no guest library. Include `<float.h>` for limits.
Use prototypes for all calls. A decimal literal like `1.25` is double,
`1.25f` is float and `1.25L` uses the same precision as double.
Mixed arithmetic uses the widest floating operand. Passing a float through
`...` promotes it to double. Integer conversions truncate toward zero.
A nonfinite or out-of-range conversion to a 32-bit integer traps.

## Choosing the target

Use a native toolchain with IEEE binary32 and binary64, matching integer
and floating byte order, round to nearest and masked floating exceptions.
Keep fast-math disabled. Signed zero, infinities, NaNs and subnormals
depend on the target's floating environment. This is a build choice.
There is no CPU probe. Check the native toolchain flags for your processor.
Single-precision FPUs can require software helpers for double operations.

For targets without an FPU use [fixed point](fixed.md) and configure
`cmake -S . -B build -DCVM_FLOAT=OFF` or use `make CVM_FLOAT=OFF` after
a clean. The compiler can still build images for other targets. A disabled
runtime rejects images requiring the missing services during verification.
An embedding must call `cvm_hal_float(&hal, &vm)` after `cvm_hal_init` and
check for zero on success. Pass NULL for the VM to unbind. The VM must
remain alive while bound. The freestanding interpreter needs no changes.

## Calling convention

Float is a 32-bit word. Double and long double occupy eight little-endian
bytes aligned to four. A double argument uses one word pointing to a value
copied on entry. The caller supplies hidden result storage for double
returns. Temporaries increase the frame size, so budget stack space for
recursive functions. Service 20 takes an operation, two operands and a
destination. Bit 8 selects double inputs (or the result for integer to
real conversion). The HAL checks every double address. See
[operation numbers](../src/fp_ops.h). The CVM2 image version is unchanged.

Static initialization supports decimal literals and simple arithmetic.
The compiler does not implement extended precision, a floating environment
API or general constant folding. Use executable expressions for calculations
that depend on intermediate rounding.

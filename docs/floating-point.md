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

Static floating initialization supports decimal literals, floating casts,
unary signs and the four basic arithmetic operations. Each intermediate
uses the operand types. For example, `double x = 1 / 2` gives zero and
`double y = 1.0 / 2` gives 0.5. See [rounding steps](../examples/float/rounding_steps.c).
The compiler does not implement extended precision, a floating environment
API or general constant folding.

## Math library

Run `bin/cvm --float-support` to check whether this runtime can bind the
services. This reports the build capability, including any native software
helpers. In Studio choose **Add math library** in the linker settings.
The project library name is `m`. From the shell use the guest archive flag
`-lm` after the source files.

```sh
bin/cvmcc examples/float/trig.c -lm -o build/trig.cvm
bin/cvm build/trig.cvm
```

Include `<math.h>`. Each function has a double version and a float extension
with an f suffix, such as `sqrtf`. The extensions evaluate using the double
function and round the result to float. They can require double support even
on single-precision hardware.

| Group | Functions |
| --- | --- |
| Angles in radians | acos, asin, atan, atan2, cos, sin, tan |
| Hyperbolic | cosh, sinh, tanh |
| Exponents and logarithms | exp, frexp, ldexp, log, log10 |
| Powers and roots | pow, sqrt |
| Rounding and decomposition | ceil, fabs, floor, fmod, modf |

See [parts.c](../examples/float/parts.c) for pointer results.
Clear `errno` from `<errno.h>` before checking for EDOM or ERANGE.
Native service 21 translates host errors, NaN results from numeric inputs
and overflow to infinity from finite inputs. Precision, underflow reporting
and exceptional inputs follow the platform math library. Final float
narrowing does not set errno. HUGE_VAL evaluates to positive infinity.
The archive includes a selectable errno definition so it works alone or
with `-lguest`. Native embedders linking the enabled HAL may also need
their toolchain's math library.

## Printing, input and debugging

Try the [hypotenuse example](../examples/float/hypotenuse.c) in a desktop
project with libraries `guest` and `m`. It prints `Length = 5.00`.
For a command-line debugging session, run these commands.

```sh
bin/cvmcc -g examples/float/hypotenuse.c -lm -lguest -o build/length.cvm
bin/cvmdbg build/length.cvm
```

At the debugger prompt use `break hypotenuse.c:7`, then `c`, `locals`,
`ptype y` and `p length`. Try `set length = 2.25` and `p length`.
Restore it with `set length = 5` before continuing. Studio locals and
watches use the same decimal display. The debugger expression evaluator
still limits calculations and conditional breakpoints to integer and
pointer expressions. Use a named temporary to inspect a computed result.

The [guest runtime](libc.md) supports decimal strtod and atof, difftime,
and printf and scanf conversions f, e, E, g and G. The host should use the
C numeric locale. Service 22 accepts only those format codes and checks
buffer ranges. Precision is limited to 64 digits. Scanning accepts signed
decimal tokens with optional exponents up to 127 characters in total.
Use strtod for longer inputs or native special values.

When building firmware without these services, use the matching
`CVM_FLOAT=OFF` guest archive. The enabled archive's shared formatting
and scanning code retains native calls even for integer-only formats.
Existing images built before this feature keep their original requirements.

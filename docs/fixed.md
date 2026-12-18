# Fixed-point arithmetic

Use `#include <fixed.h>` and link `-lfixed`. This guest archive uses existing
CVM2 instructions and has no host math dependency. For example, run
`bin/cvmcc examples/fixed/policy.c -lfixed -o build/policy.cvm`, then
`bin/cvm build/policy.cvm`.

A fixed_t is a signed 32-bit word. For q fractional bits its value is the
stored integer divided by 2^q. The sign bit counts toward the integer width.
The default Q16.16 has a step of 1/65536 and range -32768 to 32768 minus
one step. Q1.31 includes -1 and excludes +1. Q32.0 holds whole numbers.
fx_valid_q accepts 0 through 31. No precision tag occupies guest memory.
Keep the scale consistent across translation units and rescale explicitly
at boundaries.

## Target policy

Choose fixed point for processors without an FPU. Keep the representation
identical on a desktop and an embedded board. FPU targets can also use
[native floating point](floating-point.md). Fixed-point expressions always
use integer arithmetic.

## Native acceleration

Use the same source and select **one** archive at link time. The portable
`-lfixed` archive runs on the bare interpreter. The accelerated
`-lfixed_hal` archive runs the following functions and their explicit-scale
variants in native code. Existing source and Studio settings work unchanged
after rebuilding the program and updating the runtime together.

| Group | Accelerated functions |
| --- | --- |
| Arithmetic | fx_add, fx_sub, fx_mul, fx_div, fx_lerp, fx_rescale |
| Angles | fx_sin, fx_cos, fx_tan, fx_atan, fx_atan2 |
| Powers and logarithms | fx_sqrt, fx_exp, fx_log, fx_log10, fx_pow |
| Vectors and ranges | fx_hypot, fx_map, fx_min, fx_max, fx_clamp |

The portable and native builds share the integer algorithms. Each accelerated
call crosses the VM boundary once, including functions that internally use
other fixed-point operations. Decimal conversion and other helpers remain
guest code and can call the accelerated primitives.
Both support all 32 scales and the same rounding, error flags and modes.
Neither requires an FPU. The accelerated archive works with CVM_FLOAT=OFF.

```sh
bin/cvmcc examples/fixed/temperature.c -lfixed_hal -o build/sensor.cvm
bin/cvm --verify build/sensor.cvm
bin/cvm build/sensor.cvm
```

The result is `23.75 74.75`. In Studio select **Project settings → Linker →
Use HAL fixed point**. Choose **Add fixed-point library** to switch back.
Rebuild with `-lfixed` for a target without the service. There is no silent
fallback inside an accelerated image. CVM verifies every retained native call.

The desktop VM, simulator, debugger and agent bind services 23 and 24. Embedders
call `cvm_hal_fixed(&hal, &vm)` after `cvm_hal_init(&hal)` and keep that VM
alive while bound. Passing NULL for the VM removes both bindings. Service 23
takes seven words in order, the [operation](../include/cvm_fixed_ops.h),
a, b, interpolation factor, fractional bits, overflow mode and address of
the four-byte guest error word. Rescaling uses b for the source scale.

Service 24 handles angles, powers, roots, vectors and ranges. Its eight words
are the operation number, five argument slots, overflow mode and guest
error address. The first two slots carry the operands and the third carries
the scale for scaled functions. For example, atan2 uses y, x and scale.
Unscaled functions take their arguments in declaration order. Mapping uses
all five slots. Unused slots are zero. The service returns the raw result
and ORs any errors into the guest's existing flags.

Older images using only service 23 continue to work. An older runtime
cannot verify a new image that retains service 24. Use `--gc-sections`
to remove unused wrappers. Rebuild native embedders after updating the
HAL headers because the service table grew.

Invalid addresses, operation codes or modes fail the native call. Invalid
scales return zero with FX_INVALID. The HAL stores no arithmetic state
between calls. New and existing portable bytecode use the same interpreter.

See the [numeric comparison](benchmarks.md#numeric-comparison) for timing,
accuracy and guest memory measurements.

## Errors

fx_set_mode selects FX_SATURATE (default), FX_CHECKED or FX_WRAP. It returns
zero on success and -1 for invalid input, preserving the previous policy.
fx_status reads sticky flags and fx_clear clears them. Test flags with bitwise
AND. The policy and flags live in guest data and reset with the VM. Clear
before a sequence and check after it. FX_OVERFLOW means the rounded value
exceeded the signed range. Saturation selects the nearest endpoint, checked
mode returns zero and wrapping keeps the low word. All modes record errors.
Other flags are FX_DIVZERO, FX_DOMAIN, FX_INVALID and FX_BUFFER.

## Intermediate precision

The private arithmetic in libraries/fixed/wide_impl.h uses two unsigned words.
Multiplication combines four 16-bit products. Division returns a two-word
quotient and the exact remainder, including when the dividend exceeds 32
bits. The divisor must be nonzero. Scaling accepts shifts from 0 to 31.
Results round to nearest with midpoint ties away from zero. Sign is applied
after rounding so the magnitude of INT_MIN is representable throughout.
No long long, host callbacks or floating-point instructions are required.

## Basic arithmetic

Use fx_add, fx_sub, fx_neg, fx_abs and fx_mod directly on equal-scale words.
Remainder has the dividend's sign. fx_mul and fx_div keep the input scale.
For mixed precisions, fx_rescale(x, from, to) changes the number of fractional
bits. fx_from_int converts a whole number. fx_to_int truncates toward zero.
fx_floor, fx_ceil and fx_round return scaled whole numbers.

Scale-dependent operations have an explicit variant with a final bit count,
such as fx_mul_q(a, b, 24). Define FIXED_FRAC_BITS before including fixed.h
to build local wrappers for another default, as in
[scale.c](../examples/fixed/scale.c). Use --gc-sections to strip unused
wrappers. Ordinary C arithmetic on fixed_t still acts on raw integers.
An invalid scale returns zero and sets FX_INVALID. Division by zero sets
FX_DIVZERO and returns zero, except in saturation mode where a nonzero
numerator selects its signed endpoint. Remainder by zero always returns zero
and sets FX_DIVZERO. See [overflow.c](../examples/fixed/overflow.c).

## Decimal text

fx_from_string accepts surrounding ASCII whitespace, an optional sign and
a decimal point with digits on at least one side. Exponents, separators and
trailing text are invalid. Invalid input returns zero with FX_INVALID.
The parser rounds once. For q bits, the first q+1 decimal places suffice
to distinguish every binary midpoint, including at Q1.31.

fx_to_string(value, buffer, capacity, places) writes 0 through 31 decimal
places, returning the full length excluding the terminator. A nonempty
destination is always terminated. Truncation sets FX_BUFFER. Use NULL with
capacity zero to measure. An invalid request returns -1. A 45-byte buffer
covers every supported format. fx_print(value, places) uses putchar without
a newline and returns the count or -1. Each also has a final-scale _q form.
See [decimal.c](../examples/fixed/decimal.c).

## Roots, powers and logarithms

fx_sqrt returns the nearest word to the square root using a two-word
radicand. Negative arguments return zero with FX_DOMAIN. fx_log (natural)
and fx_log10 require positive arguments. fx_exp computes e raised to the
input value. fx_pow(x, y) takes two values at the same scale, including the
exponent. Integral bases raised to positive integral powers use exact
squaring, including low-word wrapping. Other powers use logarithmic
approximation. Negative bases require an integral exponent. Zero to a negative
power sets FX_DIVZERO. A zero exponent yields one, subject to the selected
overflow policy. All functions also accept a final scale via _q.

Logarithms normalize to [1, 2) and evaluate an odd series. Exponentials
separate a binary exponent before evaluating a series near zero. These
functions are approximations with 26 fractional bits in the logarithm and
range reduction. Higher output precision cannot recover discarded bits.
Very small results round to zero. Very large positive exponents outside
the reduction interval (32 times ln 2) signal overflow and return the
saturation endpoint or zero in checked and wrap modes. Use checked mode
when the range is uncertain.

## Angles

fx_sin, fx_cos and fx_tan take radians. fx_atan and fx_atan2(y, x)
return radians, with atan2 in (-pi, pi]. The zero vector returns zero
with FX_DOMAIN. Each function has an explicit _q form. Choose enough
integer bits for the angle and the result. In Q1.31 even +1 saturates.

Both libraries use a 31-step CORDIC rotation or vectoring loop. The quarter
turn and angles are stored in Q2.30. Tangent divides before rescaling.
Near odd multiples of pi/2 it is very sensitive to angle quantization.
A computed zero cosine follows the division-by-zero policy. Do not rely
on a rounded input to represent an exact pole.

## Sensor and control utilities

fx_min, fx_max and fx_clamp operate on raw values of equal scale.
An inverted clamp interval sets FX_INVALID and returns zero.
fx_lerp(a, b, t) returns a + (b - a) * t, including extrapolation.
fx_lerp_q specifies the scale of t. fx_map(x, a, b, low, high) maps the
first interval to the second. Either interval can descend. Equal input
endpoints return zero with FX_DIVZERO. Input and output intervals can
use different units. The interpolation uses full-width differences and
rounds only the final value. fx_hypot(x, y) computes the nearest vector
length using both full squares before rounding.

Try [temperature.c](../examples/fixed/temperature.c) to convert a TMP102
sample to Celsius and Fahrenheit. The Pico 2
[thermometer](../examples/simulation/thermometer.c) uses fx_rescale to
convert the sensor's four fractional bits to Q16.16 and fx_to_string to
generate the digits for both displays. Run `bin/cvmlab run thermometer`.
Its manifest links peripherals and fixed. Previously copied Studio projects
keep their own sources and library settings.

## Studio and debugger

Add the library from the Linker tab in Project settings. Set a breakpoint
on the call to fx_to_string in the thermometer project. At that stop try
`fixed 16 celsius` or add a fixed-point watch in the Debug menu. Use four
fractional bits to inspect the original sensor count named value. Both
interpretations should show the same temperature. The [debugger
guide](debugger.md#fixed-point-values) explains the output.

## Validation

Build the test binaries and select the fixed label on a POSIX host.

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --target test-binaries --parallel
ctest --test-dir build -L fixed --output-on-failure
ctest --test-dir build -R fixed.reference -V
cmake --build build --target benchmark-fixed
```

The C examples exercise the API with O0, O1 and O2 callers. If Python 3.8+
is present, the deterministic reference tests send little-endian records
to a guest and compare its result and flags to independent Python calculations.
The Python standard library is a test dependency only. The installed desktop
tests also build representative examples on Windows, Linux and macOS.

The exact tests cover all 32 scales and three policies. Python integers
supply unbounded intermediates, rational rounding and integer square roots.
The 27,288 arithmetic, scaling, geometry and integral power results must match exactly.

The remaining 2,137 cases compare Q16.16 with Python math. Inputs step by
1/16 over [-8, 8]. Logs and power use positive inputs only, the power
exponent is 1.5, atan2 uses y = ±1, and tangent excludes |cos(x)| below
0.25. Tolerances are measured against the rounded reference in raw word
units (1/65536). The limit is eight units for exp and one for other sampled
functions. In the initial hosted run the maxima were four for exp, one for
pow and zero for the other sampled operations. The tolerances apply only to the sampled points. See [benchmarks](benchmarks.md#fixed-point-workloads)
for the timing method and resource counts.

The parity test compares 19,584 additional result and status pairs between
the two archives, covering all valid scales, invalid scales 32 and 255,
three modes, signed limits and deterministic random inputs. This checks
agreement between implementations independently of the reference tolerances.
The [custom scale test](../tests/fixed/math_scale.c) also checks the VM profile
for one native call per function in the accelerated build and none in the
portable build.

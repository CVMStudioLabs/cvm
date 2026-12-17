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
identical on a desktop and an embedded board. An FPU-enabled target may
eventually provide floating-point operations separately. This library never
rewrites fixed-point expressions to use host floating point. The current
compiler has no floating-point code generator.

## Errors

fx_set_mode selects FX_SATURATE (default), FX_CHECKED or FX_WRAP. It returns
zero on success and -1 for invalid input, preserving the previous policy.
fx_status reads sticky flags and fx_clear clears them. Test flags with bitwise
AND. The policy and flags live in guest data and reset with the VM. Clear
before a sequence and check after it. FX_OVERFLOW means the rounded value
exceeded the signed range. Saturation selects the nearest endpoint, checked
mode returns zero and wrapping keeps the low word. All modes record errors.
Other flags are FX_DIVZERO, FX_DOMAIN, FX_INVALID and FX_BUFFER.

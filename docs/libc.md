# Desktop C library

Desktop Studio projects link the guest library by default. From a terminal
use `bin/cvmcc examples/libc/varargs.c -lguest -o build/demo.cvm`, then
`bin/cvm build/demo.cvm`. Use the same headers when compiling each unit.

## Variable arguments

Include `<stdarg.h>` for va_list, va_start, va_arg and va_end. Declare a
prototype ending in `...` at every call site, including function pointers.
The caller stores extra words in its own stack frame and passes one hidden
pointer. The VM instruction set and calling convention remain unchanged.
Read promoted integers, long values or pointers. A list can be copied by
assignment and must not outlive the call. Aggregates and floating point
are unsupported. Reading past the end or using a mismatched type is undefined.

## Formatted output

`<stdio.h>` provides printf, sprintf, snprintf and their v-prefixed forms.
Use snprintf for bounded buffers. Its return value excludes the terminator
and counts all characters that would have been written, even with size zero.
Supported conversions are d, i, u, o, x, X, c, s, p, n and % with integer
flags, width, precision, dynamic * fields and h, l or z sizes. Guest pointers
print as hexadecimal offsets. Unsupported conversions return a negative value.
See [format](../examples/libc/format.c) and [truncation](../examples/libc/truncate.c).

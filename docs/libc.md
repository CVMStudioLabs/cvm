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

## Standard streams

Use stdin, stdout and stderr with fgetc/getc, fputc/putc, ungetc, fgets,
fputs, fread, fwrite, fflush, fprintf and vfprintf. Each FILE tracks end of
input and errors separately. Use feof, ferror and clearerr to inspect and
reset these flags. One byte of pushback is supported. The original getchar,
putchar and puts intrinsics bypass FILE state. Use stream calls consistently
when relying on pushback or status. Console buffering belongs to the host.
Studio Run displays stderr separately. Debugger diagnostics also use stderr.
The hosted CVM2 adapter binds service 17 for stderr and flushing. The
interpreter itself remains independent of host stdio.

## Desktop files

Access is disabled by default. In Studio enable **Allow host file access**
in the desktop panel for a trusted project. It applies to local Run and Debug
and resets on project load. The CLI accepts `--files` on cvm and cvmdbg.
**This grants the guest the current user's file privileges**, including
absolute paths, overwrites, rename and deletion. Relative paths start in
Studio's project directory or the CLI working directory. Use a disposable
directory for [the file example](../examples/libc/files.c), which creates
sample.txt and replaces result.txt.

```sh
bin/cvmcc -g examples/libc/files.c -lguest -o build/files.cvm
mkdir build/file-example
(cd build/file-example && ../../bin/cvm --files ../files.cvm)
```

Open up to 13 files alongside the three console streams. Supported operations
include fopen (r, w, a with optional b and +), fclose, freopen on ordinary
files, tmpfile, remove, rename, ftell, fseek, rewind, fgetpos and fsetpos.
Use binary mode for portable byte positions. Offsets are signed 32-bit.
Call setbuf or setvbuf before first I/O on a file. The host owns the buffer
and accepts size hints up to 65536 bytes. No guest buffer address is retained.
Always check fclose for delayed write errors. Debug restart closes outstanding
handles and leaves previous file changes on disk.

The hosted adapter implements service 17 with four words (operation, slot,
two operands) defined in [cvm_stream.h](../include/cvm_stream.h).
Each VM has a private table. Only the open and path operations read guest
strings. The adapter checks offsets, terminators and modes. Errors return
-1, with -2 distinguishing a read error from EOF. Ports can implement this
same interface for another filesystem. Simulators and remote agents do not
grant host file access.

## Formatted input

Use scanf, fscanf and sscanf or their va_list variants vscanf, vfscanf and
vsscanf. Conversions include d, i, u, o, x, X, p, n, c, s, % and bracket
sets with ranges and negation. Assignment suppression (*), widths and h,
l and z sizes are supported for integer inputs. Specify a width one less
than the destination size for strings, for example `%31s` for 32 bytes.
Check the assignment count. EOF before a conversion differs from a matching
failure. For overflow diagnostics read a line and use strtol.

## Allocation

`<stdlib.h>` supplies malloc, free, calloc and realloc, including overflow
checks, reuse, coalescing and in-place expansion. The default arena occupies
256 KiB of initial data only when the allocation unit is linked. Override
CVM_HEAP_WORDS with an even word count when building heap.c for smaller
images. Guest pointers are four-byte aligned. Zero-size allocation returns
NULL and realloc(p, 0) frees p. Allocation failure sets errno to ENOMEM
and leaves an existing allocation valid. Only free live allocation bases
or NULL. This allocator assumes valid guest memory and single-threaded use.

## Strings, characters and general utilities

The C89 string.h and ctype.h families use single-byte characters and the
C locale. Comparison of raw memory uses unsigned bytes. memmove supports
overlap. strtok retains one cursor, so nested tokenization needs a different
approach. strcoll and strxfrm use byte order.

stdlib.h includes abs, labs, div, ldiv, atoi, atol, strtol, strtoul, rand,
srand, qsort and bsearch. The sort is iterative heapsort with constant extra
storage. Comparators are guest functions. The random sequence is predictable
and unsuitable for secrets. Reset errno to zero before checking for range
errors from strtol or strtoul. errno.h provides EDOM, ERANGE, ENOMEM, EIO
and EINVAL. strerror describes these portable codes.

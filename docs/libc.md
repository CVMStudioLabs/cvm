# Desktop C library

Desktop Studio projects link the guest library by default. From a terminal
use `bin/cvmcc examples/libc/varargs.c -lguest -o build/demo.cvm`, then
`bin/cvm build/demo.cvm`. Use the same headers when compiling each unit.

## Variable arguments

Include `<stdarg.h>` for va_list, va_start, va_arg and va_end. Declare a
prototype ending in `...` at every call site, including function pointers.
The caller stores extra words in its own stack frame and passes one hidden
pointer. The VM instruction set and calling convention remain unchanged.
Read promoted integers, long values, doubles or pointers. A list can be copied by
assignment and must not outlive the call. Read a promoted float with `va_arg(args, double)`.
Aggregates are unsupported. Reading past the end or using a mismatched type is undefined.

## Formatted output

`<stdio.h>` provides printf, sprintf, snprintf and their v-prefixed forms.
Use snprintf for bounded buffers. Its return value excludes the terminator
and counts all characters that would have been written, even with size zero.
Supported conversions are d, i, u, o, x, X, c, s, p, n and % with integer
flags, width, precision, dynamic * fields and h, l or z sizes. Guest pointers
print as hexadecimal offsets. Unsupported conversions return a negative value.
A [floating-point build](floating-point.md) also accepts f, e, E, g and G
with up to 64 digits of precision. Pass double or promoted float values.
Use L for long double.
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
On floating-point builds, use %f for a float pointer, %lf for a double
pointer and %Lf for a long double pointer. The e, E, g and G conversions
use the same rules. Decimal tokens can contain up to 127 characters.
The guest archive also supplies strtod, atof and difftime.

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

## Locale, time and process services

* locale.h supports the C locale. The multibyte functions in stdlib.h use
  one byte per character, with wchar_t values from 0 through 255.
* time.h uses unsigned 32-bit Unix seconds, UTC for localtime and gmtime,
  and host clock ticks scaled to milliseconds. It provides time, clock,
  mktime, gmtime, localtime, strftime, asctime and ctime. The supported
  calendar runs from 1970 into February 2106. Use a copy of the returned
  struct tm when retaining two dates. A calendar operation may reuse it.
* assert.h checks a condition and reports failure on stderr. Define NDEBUG
  before inclusion to suppress evaluation. Diagnostics omit expression text.
* exit stops the guest with a status. A selected termination unit supplies
  a reserved entry wrapper, __cvm_start, so returning from main also runs
  up to 32 atexit handlers in reverse registration order. abort terminates
  with failure and skips these handlers. Forced stops and VM traps skip them.
* signal.h supports synchronous raise with guest handlers for SIGABRT,
  SIGFPE, SIGILL, SIGINT, SIGSEGV and SIGTERM. Handlers reset to SIG_DFL
  before dispatch. Ignored signals return successfully. VM faults and host
  OS signals are independent. No asynchronous guest callbacks are installed.
* perror uses the guest errno codes. Opening an unavailable file and stream
  transfer failures report EIO. Host-specific error numbers are not exposed.

## Desktop walkthrough

1. Create a **Desktop VM** project in Studio. Keep the default guest library
   and choose Debug. Copy [words.c](../examples/libc/words.c) into main.c.
   Installed examples live under `share/cvm/examples/libc`.
2. In Program input, enter `one two`, one newline and `three` without a final
   newline. Leave Interactive input and file access off. Run the program.
   The expected output is `lines=1 words=3 bytes=13`.
3. Set a breakpoint on the line incrementing the word count. Debug, continue
   to the breakpoint, inspect c and in_word, then step over the increment.
   Continue through the remaining words. Try changing the whitespace.
4. Open **Help → Desktop C library** for this guide. To run from the shell
   use the following commands from a built checkout.

```sh
bin/cvmcc -g examples/libc/words.c -lguest -o build/words.cvm
printf 'one two\nthree' | bin/cvm build/words.cvm
```

## Compatibility limits

This is a C89-oriented library for CVM2. It does not claim full ISO C
conformance. setjmp/longjmp, host environment access and command execution are absent.
No gets or tmpnam is provided. Use fgets and tmpfile. There is no general
dynamic loader. Native libraries need explicit bindings. The embedded core
does not require these hosted services or a heap. An embedding that verifies
an image must bind all native services retained by the linker.

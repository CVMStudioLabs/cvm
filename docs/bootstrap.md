# Building the scanner with CVM

The first bootstrap milestone is a scanner compiled from the same
[scanner](../src/scan.c) and [lexer](../src/lex.h) as the native tools.
Build the host tools first. On a native build, Make and CMake then run
the new compiler to produce `lib/libguest.cva`. Cross builds can use
`sh scripts/guest-library` on a machine that can execute the tools.

## Reproduce the comparison

From the checkout root, use the following commands after a normal build.

```sh
bin/cvmcc -DCVM_BOOTSTRAP src/scan.c -lguest -o build/scan.cvm
bin/cvmcc -DCVM_BOOTSTRAP -E src/scan.c > build/scan.i
bin/cvmscan < build/scan.i > build/native.tokens
bin/cvm build/scan.cvm < build/scan.i > build/guest.tokens
cmp build/native.tokens build/guest.tokens
bin/cvmcc -DCVM_BOOTSTRAP --standalone src/scan.c -lguest -o build/scan
build/scan < build/scan.i | cmp build/native.tokens -
```

Both comparisons should exit zero with no output. The scanner reads
preprocessed C and emits a row, column, token class and original spelling.
Run the `bootstrap` CTest label to repeat the standalone comparison,
check a small program and reject a malformed literal.

## What runs inside the VM

The [console adapter](../src/bootstrap.h) uses only byte I/O for line
input and decimal token output. Guest scanner errors go to stdout and
return status 1. Discard the token stream on failure. The native scanner
retains stderr diagnostics. The guest uses two 8192-element position
tables plus line and token buffers. Check `bin/cvm --resources build/scan.cvm`
before planning a board deployment. Static storage alone understates
the RAM needed for calls and local arrays.

The archive contains ordinary C implementations of the functions listed
in [string.h](../include/string.h) and [ctype.h](../include/ctype.h).
Link explicitly with `-lguest`. Character classes use ASCII and memcpy
requires non-overlapping buffers.

## Remaining stages

The native preprocessor, parser, generator and linker still build the
scanner. Full self-hosting requires replacing or implementing their
allocation, file, diagnostic and formatted I/O dependencies, including
the parser's recovery mechanism. The preprocessor also needs the macro
forms used in host headers. Each port should first consume a recorded
input stream and match the native stage's output. Then rebuild every
stage under the VM and compare a second generation of images. Keep file
access in explicit host services so embedded programs can omit it.

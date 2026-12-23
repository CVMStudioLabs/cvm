# CVM BASIC

Compile a .bas file with cvmcc and link the guest library for console output.
Run the resulting image with cvm or step through it with cvmdbg.

    bin/cvmcc -g examples/basic/main.bas examples/basic/shift.c -lguest -o build/mixed.cvm
    bin/cvm build/mixed.cvm

The mixed example prints 42. Names fold to lowercase. Use one statement per
line and an apostrophe or REM for a comment. Diagnostics give the path,
line and column. The compiler has private scanner, symbol, IR emitter,
expression and statement modules in a single ANSI C translation unit.

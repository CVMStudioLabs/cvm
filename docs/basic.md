# CVM BASIC

Compile a .bas file with cvmcc and link the guest library for console output.
Run the resulting image with cvm or step through it with cvmdbg.

    bin/cvmcc -g examples/basic/main.bas examples/basic/shift.c -lguest -o build/mixed.cvm
    bin/cvm build/mixed.cvm

The mixed example prints 42. Names fold to lowercase. Use one statement per
line and an apostrophe or REM for a comment. Diagnostics give the path,
line and column. The compiler has private scanner, symbol, IR emitter,
expression and statement modules in a single ANSI C translation unit.

## Integers

Use DIM n AS INTEGER (initially zero), CONST limit = 10 and n = n + 1.
LET is optional. OPTION EXPLICIT before functions requires declarations.
Signed 32-bit integer arithmetic includes MOD and truncating division.
Comparisons =, <>, <, <=, >, >= return 0 or 1. NOT, AND, XOR and OR
use zero for false and evaluate both operands.

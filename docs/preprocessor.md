# Preprocessor reference

[The preprocessor](../src/pp.c) runs once per C source file. It reads headers,
selects conditional sections and expands object macros before the scanner sees
the source. Macro definitions persist across includes in the same translation
unit. Each source file starts with the definitions supplied on the command line.

## Inspect the result

```sh
bin/cvmcc -E examples/counter/main.c -o build/main.i
```

The [source](../examples/counter/main.c) includes [counter.h](../examples/counter/counter.h)
twice. Its include guard keeps the declarations from appearing twice. Find
`ticks != 10` in the output to see where the preprocessor replaced `LIMIT`.
The output separates tokens with spaces and does not preserve formatting.

## Directives

| Form | Behavior |
| --- | --- |
| `#include "name.h"` | Search the including file’s directory first, then follow the angle-bracket search order. |
| `#include <name.h>` | Search repeated `-I` directories from left to right, then the [target headers](../include) unless `-nostdinc` is set. |
| `#define NAME replacement` | Define an object macro. Replacement text may be empty. A later definition takes precedence. |
| `#undef NAME` | Remove all current definitions of the name. |
| `#ifdef NAME` and `#ifndef NAME` | Test whether a name is defined, regardless of its replacement value. |
| `#if 0` and `#if 1` | Select a branch using a literal zero or one. Only the first argument token is tested. |
| `#else` and `#endif` | Switch to the alternative branch once and close the conditional group. Groups may nest. |

For example, defining `TRACE` as `0` still selects the first branch of
`#ifdef TRACE`. Use `#undef TRACE` to select the other branch.

```c
#define TRACE 0
#ifdef TRACE
#define BUFFER_SIZE 128
#else
#define BUFFER_SIZE 32
#endif
```

Object replacements are expanded recursively when used. An active macro
cannot expand itself again until its current expansion finishes. A macro name
inside a string or character literal stays literal. Leave a space before a
parenthesized replacement, as in `#define MASK (1U << 3)`. Writing `MASK(`
immediately after `#define` requests an unsupported function macro.

## Input rules and limits

The [shared lexer](../src/lex.h) joins backslash-newline continuations before
tokenizing and skips `/* ... */` comments across lines. Use C89 block comments.
The lexer treats `//` as two slash tokens.

| Resource | Limit |
| --- | --- |
| Nested includes below the root source | 24 |
| Open conditional groups per file | 64 |
| Recursive macro expansion depth | 64 |
| Token spelling | 511 bytes |
| Logical line and macro body | Separate 8,192-byte buffers, including terminators and inserted spacing |

Keep expanded lines within the scanner's line buffer too. Unsupported features
include function macros, stringification, token pasting, predefined macros,
macro-generated include names, `#elif`, `#line`, `#pragma` and general
`#if` expressions. In particular, use `#ifdef FLAG` instead of `#if defined(FLAG)`.
Extra tokens on a directive may be ignored. Command-line macro operations run in order before each file.
For example, `-DDEBUG -UDEBUG` leaves DEBUG undefined. Use `-DCOUNT=8`
for a numeric replacement or `-DCOUNT` to define COUNT as 1.

## Standalone use and source locations

```sh
bin/cvmpp examples/counter/main.c include build/main.map > build/main.i
bin/cvmscan < build/main.i > build/main.tokens
bin/cvmparse --locations build/main.map < build/main.tokens > build/main.tree
```

The first two arguments are the source path and fallback include directory.
The optional third path receives a text map. Append any `-I`, `-D`, `-U` and
`-nostdinc` options after these paths. A line beginning with `@` selects a
file. Each subsequent pair of numbers gives the physical line and one-based
byte column of one emitted token. Macro expansions point to the invocation.
Use the map with the exact token stream from that run.

The driver manages this file automatically for [parser diagnostics](compiler.md#syntax-error-recovery).
Preprocessor failures such as missing headers, unmatched conditionals and
unterminated comments stop the stage with a diagnostic on stderr.

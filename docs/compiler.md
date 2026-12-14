# Compiler reference

The default [cvmcc driver](../cvmcc) compiles a subset of ANSI C (C89)
to [CVM1 bytecode](vm.md). All 32 C89 keywords are recognized by the scanner
and parser. [The keyword fixture](../tests/keywords.c) illustrates the
difference between syntax and execution. It parses successfully, but its
floating-point fields prevent code generation.

## Writing a program

Define one externally visible `int main(void)` for the linked program.
Declare variables at the start of each block, use prototypes before calls
and return explicit values from non-void functions. Put shared declarations
in a header and provide one definition of each external object or function.
See the [two-file counter](../examples/counter) for a complete example.

### Target types

| C type | Size | Notes |
| --- | ---: | --- |
| `char`, `signed char`, `unsigned char` | 1 byte | Plain char is signed. |
| `short`, `unsigned short` | 2 bytes | Narrow loads and assignments use sign or zero extension. |
| `int`, `long` and unsigned variants | 4 bytes | Integer operations use 32-bit words. |
| `enum` | 4 bytes | Enumerators use integer values. |
| Object pointer | 4 bytes | Byte offset in VM memory. |
| Function pointer | 4 bytes | Instruction index in the linked image. |

An array stores elements consecutively. A struct aligns fields to their
target alignment and rounds its size up to the largest field alignment.
Union fields start at offset zero. For example, [record_layout.c](../examples/vm/record_layout.c)
checks that a char followed by an unsigned int and a short occupies 12 bytes.
Use target `sizeof` and `offsetof` when inspecting layouts.

### Supported constructs

| Area | Current support | Example |
| --- | --- | --- |
| Declarations | Block scope, typedefs, enums, global objects, local and file-scope static storage, extern declarations | [Static local](../examples/vm/static_local.c) |
| Expressions | Integer arithmetic, shifts, bitwise operations, comparisons, short-circuit logic, casts, assignments, increment and decrement, comma and conditional operators | [Short-circuit logic](../examples/vm/short_circuit.c) |
| Control flow | Blocks, if/else, switch with fallthrough, for, while, do/while, break, continue, goto, labels and return | [Switch](../examples/vm/switch_fallthrough.c) |
| Arrays and pointers | Fixed bounds, inferred bounds for common initializers, indexing, address-of, dereference and scaled pointer arithmetic | [Pointer stride](../examples/vm/pointer_stride.c) |
| Aggregates | Structs and unions, member access, nested brace initializers, structure copies, parameters and returns | [Struct copy](../examples/vm/struct_copy.c) |
| Functions | Prototypes, direct calls, function pointers, nested calls and recursion. The generator accepts up to 128 explicit arguments per call. | [Indirect call](../examples/vm/indirect.c) |
| Literals | Decimal, octal and hexadecimal integers, single-byte character constants, narrow strings and common escapes | [Escapes](../examples/vm/escape_sequences.c) |

### Compile-time expressions

The generator uses a smaller evaluator for array bounds, enum values, case
labels and static integer initializers. It accepts integer and single-byte
character constants, enumerators, unary `+`, `-`, `~`, `!` and binary `+`,
`-`, `*`, `|`, `<<`. Left shift counts must be below 32. For example,
`int a[2 * 4];` works, while `int a[16 / 2];` fails even though runtime division
works. Static pointers can refer to named objects, functions or strings in
supported initializer forms. See [globals.c](../examples/vm/globals.c).

### Target headers and library

- [limits.h](../include/limits.h) supplies integer ranges and character limits.
- [stddef.h](../include/stddef.h) defines `size_t`, `ptrdiff_t`, `wchar_t`,
  `NULL` and a simple member form of `offsetof`.
- [stdio.h](../include/stdio.h) provides `EOF`, `getchar`, `putchar` and `puts`.
  Direct calls to these functions become VM I/O instructions.

There is no general host library binding, allocator, formatted I/O or file API.
Use the [preprocessor reference](preprocessor.md) for header search rules.

### Limits and incomplete checks

Floating-point code generation, bitfields, wide literals, variadic function
definitions, old-style function definitions and command-line arguments to
main are unsupported. Type checking, qualifier enforcement, arithmetic
conversions and aggregate initializers are incomplete. The parser accepts
`const` and `volatile`, but a successful build does not guarantee their full
C semantics. VM pointers address VM memory, so a volatile pointer alone
cannot access a peripheral on the host. Test code that depends on layout,
conversions or side effects against known results.

## Compilation stages

The [frontend](../src/parse.c) uses recursive descent for declarations and
statements and precedence climbing for expressions. The [generator](../src/gen.c)
resolves names, lays out objects and selects instructions. The [linker](../src/link.c)
assigns final addresses. Only the generator and linker need the target ISA.

| Stage | Input | Output |
| --- | --- | --- |
| [cvmpp](../src/pp.c) | Source path, include directory, optional map path | Preprocessed C |
| [cvmscan](../src/scan.c) | C text | Token records |
| [cvmparse](../src/parse.c) | Token records | CAST1 syntax tree |
| [cvmgen](../src/gen.c) | CAST1 | CVO1 relocatable object |
| [cvmld](../src/link.c) | Object paths | CVM1 binary |

Run these stages individually after `make` to inspect the intermediate files.

```sh
build/cvmpp examples/primes.c include build/primes.map > build/primes.i
build/cvmscan < build/primes.i > build/primes.tokens
build/cvmparse --locations build/primes.map < build/primes.tokens > build/primes.tree
build/cvmgen < build/primes.tree > build/primes.cvo
build/cvmld build/primes.cvo > build/primes.cvm
```

The original C++ backend is a separate experiment. With matching LLVM 22
development tools, Clang and a C++17 compiler, `make llvm` builds it for
`./cvmcc-llvm examples/primes.c -o build/legacy.cvm`. Its driver accepts one
source file. The rest of this reference describes the default C89 toolchain.

## Syntax error recovery

The parser reports multiple syntax errors per translation unit. It can insert
a missing delimiter, resume at the next argument or declaration, and skip a
damaged statement up to a semicolon, closing brace or switch label. It suppresses
nearby follow-on errors. A recovered parse still fails. The driver stops before
generating code for that file and leaves an existing output untouched.

The default limit is 20 reported errors. Set a positive limit for one build
with `CVM_MAX_ERRORS=5 ./cvmcc input.c -o output.cvm`. The standalone parser
also accepts `--max-errors 5`. Reaching the limit stops parsing immediately.

Diagnostics use the original path, physical line and one-based byte column of
the unexpected token. Missing delimiters point at the next token. At end of
input, the parser points just past the last token. The driver passes a temporary
source map from the preprocessor to the parser, including header origins and
macro invocation sites. Without a map the parser reports `<stdin>` and scanner
coordinates. The CAST1 format remains unchanged.

To inspect the surviving nodes of a failed parse, use the standalone stages.

```sh
build/cvmpp tests/recovery/origins.c include build/origins.map > build/origins.i
build/cvmscan < build/origins.i > build/origins.tokens
build/cvmparse --locations build/origins.map --partial < build/origins.tokens > build/partial.tree
```

The last command intentionally exits with status 1. With `--partial`, a completed
failed parse emits a CAST-ERROR1 tree with error nodes. The generator rejects
this format. Normal failed parses emit no tree. Recovery is heuristic and
applies to syntax errors only. Preprocessor, scanner and backend errors still
stop their respective stages.

## Intermediate formats

These text formats are intended for trusted build inputs. Each scanner record
contains `line:column`, a category (`kw`, `id`, `num`, `str`, `char` or `op`)
and the original spelling. The parser also accepts a line number alone and
defaults the column to 1.

A syntax tree starts with `CAST1` and a list of declarations. Each list ends
with a line containing `0`. A node has a line number, kind and spelling on
one line, followed by three child lists in [a, b, c order](../src/tree.h).
For a binary expression, a and b are its operands. For a declaration, the
three lists hold specifiers, declarators with initializers and an optional body.

A relocatable object starts with `CVO1`. Numeric fields are decimal.

| Record | Meaning |
| --- | --- |
| `L name` | Bind a code symbol to the next instruction. |
| `D name size` | Allocate a zero-initialized object at a four-byte-aligned address. |
| `B offset byte` | Write a byte relative to the current data object. |
| `W offset addend symbol` | Write the little-endian word equal to the symbol address plus addend. |
| `I opcode A B C symbol` | Emit an instruction. A dash means no relocation. A symbol replaces A on JMP or B on IMM and JNZ. |

Names starting with a dot are private to their object. The linker first
assigns addresses, then patches data references, then writes the relocated
instructions. It requires a global code symbol named `main` and rejects
duplicate definitions and unresolved references. It does not compare C types
or function signatures across objects.

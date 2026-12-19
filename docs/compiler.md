# Compiler reference

The default [cvmcc driver](../src/cvmcc.sh) compiles a subset of ANSI C (C89)
to [CVM bytecode](vm.md). All 32 C89 keywords are recognized by the scanner
and parser. [The keyword fixture](../tests/keywords.c) illustrates the
difference between syntax and execution. See [floating point](floating-point.md) for target requirements.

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
| `float` | 4 bytes | IEEE binary32 |
| `double`, `long double` | 8 bytes | IEEE binary64, four-byte alignment |
| `enum` | 4 bytes | Enumerators use integer values. |
| Object pointer | 4 bytes | Byte offset in VM memory or a host-mapped device address. |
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

- [string.h](../include/string.h) and [ctype.h](../include/ctype.h) declare
  the C89 byte string and character families. Link with `-lguest` as in the
  [scanner bootstrap](bootstrap.md).
- [limits.h](../include/limits.h) supplies integer ranges and character limits.
- [stddef.h](../include/stddef.h) defines `size_t`, `ptrdiff_t`, `wchar_t`,
  `NULL` and a simple member form of `offsetof`.
- [stdio.h](../include/stdio.h) provides `EOF`, `getchar`, `putchar` and `puts`.
  Direct calls to these functions become VM I/O instructions. Link the
  [desktop library](libc.md) for streams, formatted input and output, file
  operations, allocation, time and additional standard utilities. Include
  [stdarg.h](../include/stdarg.h) to define your own variadic functions.
- The [HAL headers](../include/hal/) expose individual drivers through
  `<hal/gpio.h>`, `<hal/uart.h>`, `<hal/spi.h>`, `<hal/timer.h>` and
  `<hal/i2c.h>`. Use `<hal/board.h>` for discovery and logical GPIO. Include
  `<hal/events.h>` for event polling. Console calls still use `<stdio.h>`.
- [gpio.h](../include/gpio.h) and [cvm_io.h](../include/cvm_io.h) wrap the
  [native call interface](host-interface.md) for CVM2. The compiler extension
  `__cvm_native(id, ...)` takes a constant ID and scalar arguments and returns
  an unsigned word. Only services bound by the host are callable.

Host services are explicitly registered. Arbitrary host library imports are unsupported.
Use the [preprocessor reference](preprocessor.md) for header search rules.

### Limits and incomplete checks

Bitfields, wide literals, aggregate variadic
arguments, old-style function definitions and command-line arguments to
main are unsupported. Type checking, qualifier enforcement, arithmetic
conversions and aggregate initializers are incomplete. The parser accepts
`const` and `volatile`, but a successful build does not guarantee their full
C semantics. Peripheral access requires an explicit MMIO region or native
function provided by the host. Test code that depends on layout,
conversions or side effects against known results.

## Optimization levels

The driver and standalone `cvmgen` default to `-O2`. Select a level per source
compilation. Linking a previously compiled object does not reoptimize it.
All levels can be linked together. The default `-mcvm2` emits CVO2 objects
and compact CVM2 images. The linker accepts a mix of CVO1 and CVO2 inputs.
For an older runtime, use `-mcvm1` at both compile and link time. This
restricts the linker to CVO1 inputs and produces a CVM1 image.

| Level | Changes |
| --- | --- |
| `-O0` | Emit the original instruction sequence with distinct temporary registers and addressable locals. |
| `-O1` or driver shorthand `-O` | Fold constant arithmetic, propagate copies, remove redundant operations and reuse temporary registers. |
| `-O2` | Also keep eligible 32-bit integer parameters and automatic variables in registers. |

At `-O1` and above, CVM2 can use literal operands, direct calls to known
functions and a single instruction for staging one argument and calling.
A comparison against a constant followed by a zero branch can become a
single signed or unsigned branch. Function pointers still use indirect
calls. At `-O2`, eligible parameters stay in their incoming slots.

The [optimizer](../src/opt.c) works one function at a time. It keeps argument
slots fixed and reserves distinct slots for values spanning basic blocks.
Within a block it reuses a temporary slot for the result of its last use.
It also redirects a single-use temporary into the destination of an adjacent
move when the temporary has a single definition. Copy
propagation tracks writes to avoid substituting a newer value for an older
snapshot. Constant folding uses the [VM arithmetic rules](../src/alu.h).
A division by zero or invalid shift stays in the instruction stream when
reachable, even when its result is unused.

The generator conservatively excludes volatile variables, address-taken
names including shadows, typedef-based declarations, brace-initialized
locals, narrow types, pointers and aggregates from register promotion.
Use `-O0` for a baseline and [profile the linked image](vm.md#profiling)
to size the VM buffers. These optimizations apply to runtime expressions.
The restrictions on compile-time initializers above still apply.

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
| [cvmgen](../src/gen.c) | CAST1 | CVO2 or CVO1 relocatable object |
| [cvmld](../src/link.c) | Object paths | CVM2 or CVM1 binary |

Run these stages individually after `make` to inspect the intermediate files.

```sh
bin/cvmpp examples/primes.c include build/primes.map > build/primes.i
bin/cvmscan < build/primes.i > build/primes.tokens
bin/cvmparse --link-locations --locations build/primes.map < build/primes.tokens > build/primes.tree
bin/cvmgen < build/primes.tree > build/primes.cvo
bin/cvmld build/primes.cvo > build/primes.cvm
```

The original C++ backend is a separate experiment. With matching LLVM 22
development tools, Clang and a C++17 compiler, `make llvm` builds it for
`bin/cvmcc-llvm examples/primes.c -o build/legacy.cvm`. Its driver accepts one
source file. The rest of this reference describes the default C89 toolchain.

## Syntax error recovery

The parser reports multiple syntax errors per translation unit. It can insert
a missing delimiter, resume at the next argument or declaration, and skip a
damaged statement up to a semicolon, closing brace or switch label. It suppresses
nearby follow-on errors. A recovered parse still fails. The driver stops before
generating code for that file and leaves an existing output untouched.

The default limit is 20 reported errors. Set a positive limit for one build
with `CVM_MAX_ERRORS=5 bin/cvmcc input.c -o output.cvm`. The standalone parser
also accepts `--max-errors 5`. Reaching the limit stops parsing immediately.

Diagnostics use the original path, physical line and one-based byte column of
the unexpected token. Missing delimiters point at the next token. At end of
input, the parser points just past the last token. The driver passes a temporary
source map from the preprocessor to the parser, including header origins and
macro invocation sites. Without a map the parser reports `<stdin>` and scanner
coordinates. See [linker diagnostics](#linker-diagnostics) for optional tree locations.

To inspect the surviving nodes of a failed parse, use the standalone stages.

```sh
bin/cvmpp tests/recovery/origins.c include build/origins.map > build/origins.i
bin/cvmscan < build/origins.i > build/origins.tokens
bin/cvmparse --locations build/origins.map --partial < build/origins.tokens > build/partial.tree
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

A relocatable object starts with `CVO2` or `CVO1`. Numeric fields are decimal.

| Record | Meaning |
| --- | --- |
| `G P line column path` | Attach a source position to the immediately following L, D, W or I record. |
| `L name` | Bind a code symbol to the next instruction. |
| `D name size` | Allocate a zero-initialized object at a four-byte-aligned address. |
| `B offset byte` | Write a byte relative to the current data object. |
| `W offset addend symbol` | Write the little-endian word equal to the symbol address plus addend. |
| `I opcode A B C symbol` | Emit an instruction. A dash means no relocation. A symbol replaces A on JMP or B on IMM, JNZ, JZ, BGEI, BGEUI, CALLD and CALL1. |

Names starting with a dot are private to their object. The linker first
assigns addresses, then patches data references, then writes the relocated
instructions. It requires a global code symbol named `main` and rejects
duplicate definitions and unresolved references. It does not compare C types
or function signatures across objects.

## Linker diagnostics

The driver passes `--link-locations` to cvmparse when compiling C into
objects or an executable, including optimized builds. This adds
`@line:column path` to CAST1 identifiers and labels. The existing
`@line path` form remains valid for debug locations. Both numbers are
one-based. The column counts bytes from the start of the physical line.
An expanded macro points to its invocation.

The generator records the identifier that defines a symbol on its
label or data allocation. References use the identifier at the call,
address expression, jump or static initializer. Instruction metadata
travels with the record through optimization. Only emitted records produce
locations. For example, an object can contain the following pair.

```text
G P 8 5 examples/desktop/converter/main.c
L main
```

The path occupies the rest of the line, including spaces. The linker binds
each position before archive selection and section collection. It reports
the unresolved reference or the duplicate definition followed by a note
at the earlier definition when available. It never rereads the sources.
The stored positions refer to the source version and paths used at compile
time. Recompile objects after moving or changing the sources.

Older objects and objects compiled with `-fno-link-locations` can be mixed
with mapped objects. Unmapped errors use an object line when available.
A missing entry point has no reference token. These diagnostics do not
invent a C source location. The new records never enter the VM image or
the CVMD1 stepping map. The linker still stops at the first error.

## Debug builds

Use `bin/cvmcc -g file.c -o build/app.cvm` to create a matching
`build/app.cvmd` beside the executable. Debug builds default to `-O0` and
also accept `-g -O1`. The optimizer preserves scope records but removes
unused operations. Some lines can disappear from stepping and breakpoint
resolution. The driver rejects `-g -O2` because promoted locals need
register location metadata. Use `-g` at both compile and link time for
separate objects. The target does not need the map.

With debug enabled the parser prefixes located tree nodes with
`@line path`. The generator emits optional G records in the object.
The linker discards those records on a regular link. With `cvmld -mcvm2
-g path.cvmd objects...` it writes a CVMD1 text file. Records start with
the final instruction index, one-based object number and record kind.
F names a function and S carries the original statement line and path.
The END record carries the instruction count and a 32-bit FNV-1a checksum
of the complete executable. This detects accidental mismatches. It does
not authenticate files. Use trusted maps and matching source checkouts.

Additional debug records use object-local IDs. T describes a type and M
a member with its byte offset. V identifies a variable, its storage class,
type and location. A records the incoming argument register and E closes
the lexical lifetime. The linker resolves D debug references into V
records with absolute RAM offsets. Frame offsets count down from the VM
stack pointer. Record types describe layout, including overlapping union
members, without retaining typedef aliases.

## Integer promotions

Unary arithmetic promotes char and short operands to the VM's 32-bit
int. A full-width unsigned operand stays unsigned. Shifts take their
result type from the promoted left operand. Adding an integer to a
pointer scales by element size in either order. The subscript operator
uses the same rule. See [shift_type.c](../examples/vm/shift_type.c)
and [pointer_sum.c](../examples/vm/pointer_sum.c).

See the [library and packaging guide](user-guide.md#libraries-and-standalone-applications) for guest archive selection, link maps and hosted deployment.

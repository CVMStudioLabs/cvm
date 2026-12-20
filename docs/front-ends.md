# Building another CVM language

CVM uses three boundaries. C syntax and type handling belong to the C
front end, including the CAST1 reader in cvmgen. The shared optimizer
and object writer consume language-independent register instructions.
The linker, debugger and VM consume files, without loading compiler code.

## Run the second front end

From the repository root after a normal build, run

```sh
bin/cvmcc -g examples/basic/main.bas examples/basic/shift.c -lguest -o build/mixed.cvm
bin/cvm build/mixed.cvm
bin/cvmdbg build/mixed.cvm
```

The example prints 42. Step with `s` twice to enter C, then step into
the BASIC function it calls. Restart and use `s`, `n`, `locals` to inspect
the computed value. Both source files contribute to the same CVMD1 map.
The expression inspector uses the debugger's C expression grammar.

The experimental integer BASIC dialect accepts one statement per line.
A file contains one or more `FUNCTION name(parameters)` blocks. Each
ends with `RETURN expression` followed by `END FUNCTION`. Parameters
and `LET name = expression` introduce local integers. Reassignment is
allowed. Parentheses, function calls, decimal word literals, unary minus,
addition, subtraction, multiplication and signed division are supported.
Use an apostrophe or REM for comments. Symbols fold to lowercase, so use
lowercase C names. The linker resolves names and the VM checks arity.
Use `PRINT expression` with the default compact SDK and `-lguest`.
The distributed guest archive needs CVM2. Both targets support pure
integer functions. Strings, loops, conditionals and implicit declarations
are outside this initial dialect. Limits include 63-character identifiers,
128 bindings per function, 128 call arguments and expression depth 64.

## Register IR version 1

Include `<cvm/cvm_ir.h>` from the installed host headers and link
`libcvm_ir.a`. The compiler library is independent of the embedded runtime.
Each front end owns its records and strings, which must survive serialization.
The in-memory layout is a source interface. Recompile clients with the SDK.
External compilers can also write CVO directly.

1. Resolve types, names and platform-independent source semantics first.
2. Build a linked list of zero-initialized Record entries. Set op and the
   three word operands according to isa.h. Set label to a symbol or "-".
   LABEL introduces a name. DEBUG_RECORD carries the text after G.
   The path, row and column fields record a binding or relocation.
   The independent file and line fields record instruction stepping.
3. Set ENTER operands to register count, incoming word count and frame
   bytes. Pass each complete function from ENTER through a null next
   pointer to cvm_ir_optimize before appending another function. Pass
   the register count and a nonzero compact flag for CVM2. Every
   register operand must be in range. The optimizer trusts compiler IR.
   Omit this call at optimization level zero.
4. Write the header, data and type declarations, then call cvm_ir_write
   with the chain including function labels. Check the return value for
   write errors. The writer omits records marked OMIT.

## Guest ABI and object files

External names are case sensitive. A leading dot makes a name local to
its object. A guest word is 32 bits. Memory addresses are byte offsets
and code addresses are instruction indices. Integer interoperation uses
one word per argument, in declaration order, and one word for a result.
Evaluate nested calls before PUSH. CALL and RET preserve caller registers
apart from the destination. The entry point is main with zero arguments.
See the [frame layout, aggregate convention and executable header](vm.md#calls-and-local-storage).
The integer bridge does not promise a language-independent layout for
managed strings, floating values, arrays or user-defined aggregates.
Agree on explicit data layouts and storage lifetime at each such boundary.

Objects start with CVO1 or CVO2 and a newline. Use decimal fields and one
record per line. CVO1 uses opcodes through PUTS. CVO2 adds compact operations
and requires CVM2. A CVA1 archive concatenates complete objects after its
header. Symbols trigger member selection.

| Record | Meaning |
| --- | --- |
| L name | Code label at the next instruction |
| D name size | Zero-filled data section of size bytes |
| B offset byte | Initialize one byte in the current section |
| W offset addend name | Write the symbol address plus addend as a little-endian word |
| I opcode A B C name | Instruction with optional symbol, using a dash for none |
| G P row column path | Link diagnostic site for the following definition or reference |
| G F name | Function for the debug map |
| G S line path | Instruction source location |

JMP relocates A. Other branches, direct calls and IMM relocate B.
Keep paths free of line breaks. Use `-fno-link-locations` when shipping
path-independent archives. Debug maps still carry source paths with `-g`.
See the [debug transport](debug-protocol.md) for remote access.

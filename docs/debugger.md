# A debugger for CVM

Design proposal. The current interpreter runs to completion or a trap. It has
no debugger commands yet.

## First milestone

Start with a hosted `cvmdbg` executable. It would load the same CVM2 or CVM1 image as
`cvm` and use the same instruction implementation. A caller debugging a failure
should be able to answer three questions immediately.

1. Which instruction failed, and what were its input operands?
2. Which callers led to it?
3. Which write last changed a suspect memory location?

For a concrete first test, compile `tests/traps/divide_zero.c`. Step through
the load of the zero-valued global. After SDIV traps, show the instruction
index, the decoded source register numbers and values, and the call stack.
Keep the faulting instruction selected until restart. This scenario needs no
compiler changes or debug information.

## Interpreter boundary

Today `cvm_run` keeps pc, data size, code size, sp, register base and count,
depth, pending argument count and entry state in local variables. A pause
must preserve all of these, including the interval between PUSH and CALL.
Move them into a caller-owned execution state that also borrows the image,
length and Cvm buffers. Keep `cvm_run` as the existing convenience API.
A possible C89 interface is

```c
typedef enum { CVM_READY, CVM_HALTED, CVM_TRAPPED } CvmStatus;
CvmStatus cvm_start(CvmState *state, Cvm *vm,
                    const unsigned char *image, size_t length);
CvmStatus cvm_step(CvmState *state);
```

Initialization validates the image and copies static data once. A step executes
exactly one instruction. Keep the current instruction index until execution
succeeds. The existing fetch increments pc immediately, so recording its
original value matters for jumps, calls and traps. A terminal step should
return the same status without repeating I/O. Restart explicitly resets state
and reloads static data. Console input and other external effects cannot be
rewound automatically.

Keep the command parser, breakpoint table, disassembly formatting and symbol
lookup in the host executable. Use a shared dispatch implementation for
single-step and continuous execution. Measure code size and throughput against
the current loop before selecting the default embedded configuration.

## Stop and inspect

| Proposed command | Behavior |
| --- | --- |
| `disasm 20 5` | Decode five instructions starting at zero-based instruction index 20 |
| `break 20` | Stop before instruction 20 using a host-side table, preserving read-only images |
| `step` | Execute one instruction, even at a breakpoint |
| `continue` | Skip the current breakpoint once, then check each subsequent pc, including loop re-entry |
| `next` | On CALL, CALLD or CALL1, run to its return pc at the original depth, respecting other stops |
| `regs` | Display active registers in hexadecimal and signed decimal |
| `mem 16 8` | Read eight bytes at data offset 16 with bounds checks |
| `bt` | Show current pc and saved caller sites, using saved return pc minus one |
| `watch 16 4` | Pause after a successful STORE, COPY or FILL overlaps this byte range |

Instruction indices and data offsets are different address spaces. Show the
space explicitly. For watchpoints, capture the destination and length before
execution and compare the old and new bytes afterward. Report the writing pc.
Keep debugger input separate from the program's IN callback so a command file
can drive repeatable CTest sessions.

## Source-level debugging later

Extend the parser’s existing source location map through the serialized
syntax tree. Let the generator emit optional
object-relative instruction ranges. The linker can relocate these alongside
symbols into a companion map keyed to the exact image. The current parser's
preprocessed line numbers alone cannot reliably identify original source.
A missing or mismatched map should leave instruction debugging usable.
Add variable locations and lexical lifetimes after source stepping works.

## Acceptance tests

- Run the same small VM fixtures continuously and one step at a time. Compare
  full result, output bytes, final memory and any trap.
- Pause after PUSH, on entry, deep in recursion and just before RET. Resume
  and compare against uninterrupted execution.
- Stop twice at a loop breakpoint without modifying any image bytes.
- Check watchpoints on overlapping copies, zero-length fills and failed stores.
- Bound scripted runs by instruction count so an infinite loop can be stopped.
- Verify that production builds need no terminal, debugger storage or map file.

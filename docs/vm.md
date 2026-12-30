# CVM virtual machine

CVM is a 32-bit register machine. The [interpreter core](../src/core.c)
runs a linked image from a byte buffer. The [hosted runner](../src/vm.c)
loads that buffer from a file and connects byte I/O to standard input and
output. An embedded host can supply its own buffers and callbacks without
a filesystem, heap or console.

## Execution model

The VM keeps three kinds of storage separate.

| Storage | Contents | How the program refers to it |
| --- | --- | --- |
| Read-only image | Header, initial data, instructions and optional wide operands | The program counter and function pointers are instruction indices. |
| Writable linear memory | A copy of the initial data, followed by an upward-growing stack for addressable locals | Data pointers are byte offsets. Address zero traps on access. |
| Host-managed execution state | Register words and saved call frames | Register numbers are relative to the current function. Call metadata has no guest address. |

The linker reserves the first 16 data bytes and instruction index zero.
The entry index points at the first instruction of `main`. On each run the
interpreter checks the header, copies the initial data and sets the stack
top to the data length. It does not clear the rest of linear memory. A
function must execute ENTER first. Execution continues until the outermost
RET or a trap.

Operand validation follows each instruction's encoding. For instance,
CALL reads its target from a checked register, while CALLD and CALL1
carry a literal instruction index. LOAD and STORE check the address
register before checking the access width. COPY and FILL validate the
registers and destination range before writing any bytes. COPY also checks the
entire source, even for a self-copy. The interpreter takes the byte count,
addresses and fill byte from the registers once. It copies a rightward
overlap from the end so that each source byte survives until read.
A block operation remains a single debugger step. The continuous,
profiling and stepping interpreters share these checks.

A host can also register native functions and address ranges for scalar
device accesses. See the [host interface](host-interface.md) for the
callback contract, permissions and simulator.

### A small program

This example shows decoded instructions, not assembler input. It returns
42 using two temporary registers and a result register.

| Index | Opcode | A | B | C | Effect |
| ---: | --- | ---: | ---: | ---: | --- |
| 1 | ENTER | 3 | 0 | 0 | Allocate registers 0 through 2 with no arguments or locals. |
| 2 | IMM | 0 | 40 | 0 | Put 40 in register 0. |
| 3 | IMM | 1 | 2 | 0 | Put 2 in register 1. |
| 4 | ADD | 2 | 0 | 1 | Add registers 0 and 1 into register 2. |
| 5 | RET | 2 | 0 | 0 | Return register 2. |

### Calls and local storage

1. PUSH stages each argument word immediately after the caller's register
   range. The caller supplies arguments in order.
2. CALL saves the return index, register base, register count, stack top and
   result destination in a frame. It moves the register base to the staged
   arguments and jumps to the index in the target register.
3. ENTER checks the argument count and remaining capacity. It preserves the
   argument registers, zeroes the remaining registers and advances the stack
   top by the requested number of local bytes.
4. LOCAL computes a byte address by subtracting an immediate offset from
   the new stack top. For example, starting at 32 and reserving 12 bytes
   gives a top of 44. LOCAL with offset 4 produces address 40.
5. RET restores the caller and writes the returned word to the destination
   saved by CALL. Returning from main stores the full word in `vm.result`.

The compiler passes a structure by address and copies it into the callee's
local storage for a by-value parameter. A structure return uses an additional
first argument pointing to storage reserved by the caller.

## Image format

The interpreter reads both CVM2 (the default) and CVM1. All words are
32-bit little-endian. Bytewise decoding allows an unaligned, read-only
image in flash. Both versions use this header and data layout.

| Byte offset | Field |
| --- | --- |
| 0 | Four ASCII bytes `CVM2` or `CVM1` |
| 4 | Entry instruction index |
| 8 | D, initial data size in bytes, including the reserved prefix |
| 12 | N, instruction count, including the reserved instruction |
| 16 | D initial data bytes |
| 16 + D | Instruction stream |

### CVM2 compact encoding

Instruction i starts at `16 + D + 4*i`. The common case uses four bytes
in opcode, A, B, C order. Each operand is zero-extended. When any operand
exceeds 255, the linker sets bit 7 of the opcode byte and uses the other
three bytes as a little-endian index into a table immediately after the
instruction stream. Table entry j starts at `16 + D + 4*N + 12*j` and holds
three full words A, B and C. A final word stores the table entry count W,
including zero for an empty table.

The interpreter checks that W is at most N and the exact length is
`20 + D + 4*N + 12*W` bytes. It bounds-checks each wide index on fetch.
Branch targets, function pointers and profiler locations remain instruction
indices. No decompression buffer or address map is needed.

### CVM1 legacy encoding

Instruction i starts at `16 + D + 16*i` and contains four words in opcode,
A, B, C order. The exact file length is `16 + D + 16*N` bytes. Only opcodes
0 through 34 are valid. The [opcode enumeration](../src/isa.h) defines
the wire values for both versions.

## Instruction reference

`R[A]` means the value of register A. An operand without brackets is an
immediate value. Unused fields are normally zero.

| Code | Instruction | Operation |
| ---: | --- | --- |
| 0 | ENTER | Reserve A registers including B argument words, plus C local bytes. |
| 1 | IMM | Set R[A] to B. |
| 2 | MOV | Set R[A] to R[B]. |
| 3 | LOCAL | Set R[A] to the current stack top minus B. |
| 4 | LOAD | Read C bytes from address R[B] into R[A], zero-extending. |
| 5 | STORE | Write the low C bytes of R[A] at address R[B]. |
| 6 | COPY | Copy R[C] bytes from address R[B] to address R[A]. Overlap is allowed. |
| 7 | FILL | Write the low byte of R[B] to R[C] bytes starting at R[A]. |
| 8–10 | ADD, SUB, MUL | Add, subtract or multiply R[B] and R[C]. Keep the low 32 bits in R[A]. |
| 11–14 | UDIV, SDIV, UREM, SREM | Divide R[B] by R[C] or take the remainder, unsigned or signed. Write R[A]. |
| 15–17 | AND, OR, XOR | Combine R[B] and R[C] bitwise into R[A]. |
| 18–20 | SHL, SHR, SAR | Shift R[B] left, logically right or arithmetically right by R[C] into R[A]. |
| 21–22 | EQ, NE | Compare R[B] with R[C] for equality or inequality. Write 0 or 1 to R[A]. |
| 23–26 | ULT, ULE, SLT, SLE | Compare R[B] with R[C] for less than or less than or equal, unsigned or signed. Write 0 or 1 to R[A]. |
| 27 | JMP | Jump to instruction A. |
| 28 | JNZ | Jump to instruction B if R[A] is nonzero. |
| 29 | PUSH | Stage R[A] as the next argument. |
| 30 | CALL | Call the function at index R[B]. Save A as the return destination. |
| 31 | RET | Return R[A]. |
| 32 | OUT | Write the low byte of R[B]. Return that byte in R[A] on success. |
| 33 | IN | Read one byte into R[A]. |
| 34 | PUTS | Write the NUL-terminated string at R[B], then a newline. Set R[A] to zero on success. |
| 35–53 | ADDI through SLEI | CVM2 immediate forms of codes 8–26 in the same order. Use the literal C in place of R[C], with the same arithmetic and traps. |
| 54 | JZ | Jump to B if R[A] is zero. |
| 55–56 | BGEI, BGEUI | Jump to B if R[A] is greater than or equal to literal C, signed or unsigned respectively. |
| 57 | CALLD | Call instruction B directly with the staged arguments. Save A as the result destination. |
| 58 | CALL1 | Stage R[C] as the sole argument and call B directly. Return into R[A]. Any earlier pending argument traps. |
| 59 | NATIVE | CVM2 only. Call host service B with C staged argument words and write the result into R[A]. No guest call frame is created. |

LOAD and STORE accept widths of 1, 2 or 4 and use little-endian byte order.
Signed operations interpret the high bit as the sign bit. Signed division
truncates toward zero and the remainder follows the dividend's sign. Dividing
the minimum signed word by −1 produces `0x80000000` in the VM. These are
instruction semantics. C source still has its own rules for overflow.

### Integer execution

ADD, SUB and MUL share a direct execution path with ADDI, SUBI and MULI.
After register validation the interpreter reads the right operand before
writing the destination, so either input may alias the result. Unsigned
32-bit operations wrap modulo 2^32. Division and shifts still use the
checked arithmetic helper. The profiler counts the original opcode, and
a debugger step still executes one instruction. These changes require
no bytecode conversion.

## Instruction debugging

The [hosted debugger](debugger.md) uses the same instruction indices as
the profiler. Use `bin/cvmdbg build/primes.cvm` and enter `help` to begin.

## Profiling

```sh
bin/cvm --profile build/primes.cvm
bin/cvm --profile-pc build/primes.cvm 2> build/locations.txt
```

Both modes keep the program’s stdout and exit status intact. The report goes
to stderr, including when a trap interrupts execution. The total counts fetched
instructions, including the faulting instruction if it was fetched. Each
`opcode NAME count` line reports a nonzero count for a recognized opcode.
The detailed mode also emits `pc index count` for every visited instruction
index. These indices refer to the linked image, not C source lines.

- `peak_registers` counts live register words, including queued arguments.
- `peak_stack_bytes` counts local storage above the initial data region.
- `peak_frames` counts saved callers. Running main alone uses zero saved frames.

The [profile API](../src/profile.h) takes a zero-initialized CvmProfile in
addition to the normal run arguments. Optionally provide a zeroed array of
unsigned long counts and its capacity. Indices beyond that capacity are skipped.
Counts saturate at ULONG_MAX. The build compiles the core twice. Only the
profiled object contains counters. The normal loop has no profiling checks.
The [benchmark runner](../benchmarks/runner.c) shows both calls.

## Embedding the VM

See the [embedded reference platform](embedded.md) for the Feather RP2350 port and a Linux memory-budget check. The [roadmap](roadmap.md) covers the resident monitor and IDE.

Compile [core.c](../src/core.c) with [cvm.h](../src/cvm.h) and
[isa.h](../src/isa.h) and [alu.h](../src/alu.h). The core includes only the host's `limits.h` and
`stddef.h`. It requires eight-bit bytes and an unsigned int or unsigned long
of exactly 32 bits. Use the host compiler's headers when building the core.
The repository's `include/` directory is for guest programs.

```c
const char *cvm_run(Cvm *vm, const unsigned char *image, size_t length);
```

For a host using the same ABI as the build, you can also link your application
against `lib/libcvm_core.a` and use `-Isrc` to find `cvm.h`. Rebuild the core
with the target toolchain when moving to a different architecture.

The caller owns the image and all buffers for the duration of the call.
Provide a writable byte array and its byte count, a Word array and its word
count, and a Frame array and its frame count. Use separate state and writable
buffers for concurrent executions. The image can be shared.

The optional [HAL library](hal.md#console-only) can install a custom,
buffered or UART console in the same callback slots.

The optional `input(context)` callback returns a byte or a negative value for
EOF. The optional `output(byte, context)` callback returns a nonnegative value
on success. Missing callbacks, EOF and I/O errors give the guest
`0xffffffff` in the result register. An invalid string address or missing
terminator causes a trap.

On success `cvm_run` returns NULL. On failure it returns a static diagnostic
string. Read `vm.result` only after success. [The embedded test](../tests/embedded.c)
is a complete example using a read-only image, 512 bytes of VM memory,
128 register words and eight frames. Its build generates `counter.inc` from
the linked counter program.

### Sizing and failures

| Resource | Hosted default | Sizing rule |
| --- | ---: | --- |
| Linear memory | 4 MiB | Initial data plus peak live local storage |
| Registers | 65,536 words | Sum of live register windows and any staged arguments |
| Saved frames | 1,024 | Maximum nested calls below main |
| Code | 1,048,576 instructions | Image limit set by MAX_CODE |

To try a smaller hosted configuration after `make`, run

```sh
cc -std=c89 -pedantic-errors -DMEMORY=4096 -DMAX_REGS=512 -DCVM_FRAMES=16 \
   -Isrc -Iplatform/linux/sim src/vm.c platform/linux/sim/sim.c platform/linux/sim/replay.c \
   lib/libcvm_sim.a lib/libcvm_hal.a lib/libcvm_core.a -o bin/small
bin/small build/counter.cvm
```

This command assumes the [counter image](user-guide.md#link-multiple-files)
has been built. The file buffer and host overhead are additional to the
listed guest storage.

The interpreter traps on malformed images, invalid instructions or register
indices, bad function entry, mismatched arguments, exhausted storage,
out-of-range memory access, division by zero and shifts of 32 or more.
The hosted runner prints a diagnostic and returns 125 on failure. On success
it returns the low byte of the result.

**Use trusted programs.** Memory checks cover the whole linear region.
They do not isolate individual C objects or stack frames. The interpreter
has no instruction budget, and a loop can run indefinitely.

## Preflight, execution budgets and faults

`cvm --verify file.cvm` starts a session and scans all instructions without
running them. Select the intended target first. Verification checks image
structure, entry, opcode, branch ranges, scalar widths, individual frame
capacity and native bindings including arity. It is deliberately strict
about even unreachable native calls. Dynamic addresses, indirect calls,
register use and aggregate stack depth still need runtime checks.

Use `--resources` to record the eight-digit image checksum and
`--expect HEX` to check that value before execution. FNV-1a detects common
accidental changes. It cannot establish provenance or replace signing.
For HAL version compatibility use the guest discovery services.

`cvm --budget 10000 file.cvm` stops after at most 10000 attempted
instructions. A trap or exhausted allowance returns 125 with PC and
depth. The ordinary fast interpreter and profiler remain separate.

An embedded scheduler can call `cvm_verify` immediately after a successful
`cvm_start_host`. Then call `cvm_slice(&state, quota, &used)`. READY
means the scheduler may yield and resume with another quota. A zero quota
does no work. HALTED and TRAPPED are stable. Record the PC, depth and
diagnostic before deciding whether to restart. Stop device producers,
restore RAM and peripheral state and call the start function again for
a cold restart. External I/O cannot be undone. A board's watchdog policy
must account for blocking callbacks and real elapsed time separately.

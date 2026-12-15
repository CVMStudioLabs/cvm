# Debugging CVM bytecode

`bin/cvmdbg` is a hosted, instruction-level debugger for CVM2 and CVM1
images. It shares the [VM interpreter](../src/core.c) with `cvm`. You can
inspect existing images without recompiling them or adding debug information.

## First session

Build the [tools](user-guide.md#build-and-run), then compile the
[divide-by-zero example](../tests/traps/divide_zero.c) from the project root.

```sh
bin/cvmcc -O2 tests/traps/divide_zero.c -o build/div.cvm
bin/cvmdbg build/div.cvm
```

The debugger stops before the first instruction of `main`. Enter these
commands one at a time.

```text
disasm 1 6
break 4
continue
mem 16 4
step
continue
regs
bt
quit
```

With the current compiler, instruction 4 loads the global variable `n`.
The memory dump at byte offset 16 shows four zero bytes. Stepping executes
the load and selects the division. Continuing reports the trap.

```text
trap at pc 5: division by zero
-> pc 5  SDIV 1 0 1
r0 = 0x00000005 (5)
r1 = 0x00000000 (0)
```

Read the fields as opcode, A, B and C. For SDIV the destination is r1,
the dividend is r0 and the divisor is r1. The failed instruction leaves
the divisor visible. The arrow marks the selected instruction. A trap or
the outermost RET keeps that instruction selected until `restart`.
See the [instruction reference](vm.md#instruction-reference) for operand
meanings. Optimization and image format can change instruction indices.

## Commands

A PC is a zero-based instruction index. A data address is a byte offset
in guest linear memory. Numeric arguments accept decimal, `0x` hexadecimal
and leading-zero octal.

| Command | Effect |
| --- | --- |
| `where` | Show the selected instruction, its available source registers and any halt or trap. |
| `disasm [PC [count]]` | Decode instructions without executing them. Defaults to one instruction at the selected PC. |
| `step` or `s` | Execute one instruction, entering calls. |
| `next [limit]` or `n` | Step over CALL, CALLD or CALL1 until the return PC at the original depth. Other instructions take one step. |
| `continue [limit]` or `c` | Resume until a stop. The current breakpoint is skipped once and remains active on loop re-entry. |
| `break PC`, `delete PC` | Set or remove a breakpoint before the specified instruction. The image remains read-only. |
| `regs` | Show call depth, stack pointer, active registers and pending arguments. Register values include hex and signed decimal. |
| `bt` | List the current PC and each caller's call instruction, starting with the nearest caller. |
| `mem offset count` | Show a bounded range of data bytes in hexadecimal. |
| `watch offset count` | Watch a data range. Each watch command replaces the previous watch. |
| `watch event [kind [source]]` | Stop after delivery of a matching event on a simulator. |
| `unwatch` | Disable the watchpoint. |
| `restart` | Clear hosted guest memory, reload initial data and return to entry. Breakpoints and the current watch persist. External I/O is not rewound. |
| `help`, `quit` or `q` | Show commands or exit. |

Both `next` and `continue` respect breakpoints, watches and traps. Each
defaults to 10,000,000 instructions. Use `continue 1000` to stop sooner.
The limit bounds VM instructions. A blocking host input callback can still
wait for a byte.

### Find a writer

Compile [volatile_word.c](../examples/vm/volatile_word.c) and follow the
two writes to its local variable.

```sh
bin/cvmcc -O2 examples/vm/volatile_word.c -o build/port.cvm
bin/cvmdbg build/port.cvm
```

```text
watch 16 4
continue
continue
mem 16 4
quit
```

A watch stops **after** a successful STORE, COPY, FILL or simulated event
delivery that overlaps the range. Empty polls do not trigger a watch.
The report gives the writing PC, the intersection and the first
changed byte, or says the bytes were unchanged. The selected PC is now the
next instruction. Failed writes and zero-length operations do not trigger
the watch. Use `restart` to repeat a run with a watch set in advance.

## Simulated devices

The [board profiles](hal.md#board-profiles) also work with `cvmdbg`.
Use `devices` to see the selected wiring and logical LED and button states. On `sim-f446re`, `gpio 0`
presses the active-low button and `gpio 0x2000` releases it.

Run `bin/cvmdbg --target sim build/gpio.cvm` with the
[GPIO example](host-interface.md#run-a-simulated-peripheral).
Use `devices` to inspect GPIO and virtual time, `gpio 0x42` to set input
bits, and `watch 0x40020014 4` to stop on output writes from either a native
call or STORE. GPIO, event and RAM watches share a single slot.
It inspects simulator state without issuing an extra MMIO read. The `mem`
command stays within RAM. Restart resets the devices and preserves the watch.

Use `i2c reg [count]` to inspect the register bank at simulated address
`0x50`. The default count is one. Registers run from 0 to 255 and a range
must fit without wrapping. For example, after running the
[I²C example](../examples/vm/i2c.c), `i2c 6 3` displays `00 2a 00`.
The debugger reads simulator state directly, so inspection never calls a
driver or consumes guest input.

## Inject and inspect events

Compile the [event example](../examples/hal/events.c) and start a simulator.

```sh
bin/cvmcc examples/hal/events.c -o build/events.cvm
bin/cvmdbg --target sim-f446re build/events.cvm
```

Enter these commands while the program is paused.

```text
advance 25
event 1 2 65
event 1 2 66
events
continue
events
```

The first inspection shows two pending records, zero losses and the oldest
record at 25 ms. The guest prints `AB` on stdout when resumed. The final
inspection shows an empty queue. Debugger diagnostics go to stderr.

| Simulator command | Effect |
| --- | --- |
| `advance ms` | Advance the same 32-bit virtual clock used by guest delays, without executing instructions. |
| `event kind source value` | Post a record at the current virtual time. The example prints values for kind 1 from device 2. |
| `events` | Inspect the pending count, loss count and every pending record in FIFO order without removing anything. |

All three event fields accept unsigned 32-bit values. Changing GPIO input
does not automatically inject events. A full queue drops the newest event
and reports a diagnostic. Restart clears the queue, loss count and clock.
See the [HAL event contract](hal.md#native-interrupts-and-guest-events).

### Stop on delivery

With the same image loaded, try this sequence.

```text
restart
watch event 1 2
event 3 2 99
event 1 2 65
event 1 2 66
continue
events
unwatch
continue
```

The guest consumes kind 3 without stopping. The debugger stops after the
poll for value 65 writes the record to RAM, before the guest prints it.
Only value 66 remains pending. The last `continue` prints `AB` and halts.

Use `watch event` for any delivery, `watch event 1` for kind 1 from any
source or `watch event 1 2` to require both fields. Zero matches a literal
zero. Posting an event, inspecting the queue and polling an empty queue
do not trigger this watch. Restart preserves the filter. Use `unwatch` or
set a different watch to replace it.

## Scripted sessions and guest I/O

Both [console routes](hal.md#try-two-console-routes) preserve the same
separation between commands and guest bytes. Debugger output goes to stderr
and guest output goes to stdout. By default
stdin supplies commands and guest reads return EOF. Use `--input file` to
supply guest bytes. With `-x file`, the debugger reads commands from the file
and leaves stdin for the guest unless `--input` is also given.

```sh
bin/cvmcc examples/vm/echo.c -o build/echo.cvm
printf 'continue\\nquit\\n' > build/echo.dbg
printf 'hello\\n' | bin/cvmdbg -x build/echo.dbg build/echo.cvm 2> build/echo.log
```

Use one command per line. Blank lines and lines beginning with `#` are
ignored. A normal debugger exit returns zero, including after inspecting a
guest trap. Invalid scripts or arguments return 2. An image load failure
returns 125. See the [scripted tests](../tests/debug/check.sh) for examples.

## Stepping API and embedded use

The [C89 interface](../src/debug.h) borrows the image, VM and buffers for
the lifetime of the session. Allocate a separate `CvmState` for each VM.

- `cvm_start(&state, &vm, image, length)` validates the header, copies
  initial data and selects the entry PC. The caller owns initialization of
  memory beyond that data region.
- `cvm_decode(&state, pc, &instruction)` reads one instruction without
  changing the state. It returns NULL on success or a diagnostic on failure.
- `cvm_step(&state)` executes one instruction when ready. It returns
  `CVM_READY`, `CVM_HALTED` or `CVM_TRAPPED`. Inspect `vm.result` on halt
  and `state.error` on trap. Further steps preserve terminal state and
  cannot repeat guest I/O.

The static library keeps the stepping implementation in a separate object.
Applications using only `cvm_run` need no debugger storage or terminal.
When compiling the core directly, define `CVM_STEP` for the stepping object
and compile the regular object separately if both APIs are needed. The host
owns the command parser, breakpoint table and watch snapshots.

## Future work

The [STM32 port](embedded.md) could expose the same execution state over
a serial connection while keeping command parsing on the development host.
Serial transport and on-board testing are pending.

Source stepping needs original source locations in the serialized syntax
tree, instruction ranges from the generator and a linker-produced map tied
to the exact image. Instruction debugging should remain available when a map
is absent or mismatched. Named variables also need location and lifetime
information for optimized code.

## Symbolic locations

Compile with `-g` and keep the companion `.cvmd` alongside the executable.
Use `info functions`, `list`, `break add` or `break source.c:5`. Paths
are resolved from the build working directory. Use a full recorded path
when basenames conflict. An absent or mismatched map leaves PC commands
available. Source files must still correspond to the build.

With a mapped PC, `step` follows a source line into calls and `next` steps
over calls. A backward branch can stop on the same line. Use `stepi` and
`nexti` for individual instructions. `finish` runs through the current
function return. `until 10` runs to line 10 in the current file.
`bt` annotates saved call sites with function names and source locations.

Select callers with `up`, `down` or `frame N` (zero is current).
Use `args`, `locals`, `globals`, `print name` and `ptype name`.
Selection affects source and variable inspection. Execution resets it.
Locals at a declaration may still contain the previous contents of RAM.

## Inspect and change values

`print` (or `p`) evaluates an expression in the selected frame.
`ptype` describes the resulting layout. Try `p array[1] + p->b`,
`p *(&x)`, `p (x & 4) != 0` and `set x = array[2] + 5`.
The evaluator supports integer arithmetic, shifts, comparisons, bitwise
and logical operators, parentheses, address-of, dereference, fields,
indexing and int pointer casts. It uses guest RAM only. Function calls,
increments, general casts and assignments inside expressions are unsupported.
Only `set` changes memory. The destination must be a RAM-backed scalar.
Writes use the destination width and do not execute the guest.

## Managing stops

Use `break add if n == 4` or `tbreak source.c:11` for a one-shot stop.
`info breakpoints` lists IDs, enabled state, PCs, successful hit counts and
conditions. Use `disable 1`, `enable 1` and `delete #1`. Bare numbers in
`delete` still mean PCs. Repeating a location replaces its condition.
There are 255 numbered breakpoints. A condition error stops execution.

`watch x` sets the primary slot. Use `addwatch x`, `rwatch x` and
`cwatch x` for additional write, read and change watches. Each accepts a
RAM object expression without spaces or an offset and length. `rwatch`
covers LOAD, COPY source and PUTS. Use `info watches`, `unwatch 2` or
`unwatch` to clear all. The 15 extra slots coexist with the primary
RAM, event or GPIO watch. Addresses stay fixed even when a frame returns.

## Console view

Start `bin/cvmdbg --tui build/app.cvm` on an ANSI terminal at least
80 columns by 24 rows. A virtual 78 by 12 cell buffer pins source,
breakpoint markers, the selected frame and status above a scrolling
command area. Enter the same commands as at the normal prompt. Use
`screen` for a plain snapshot. `run` restarts and continues. Ctrl-C
interrupts execution at a VM instruction boundary. It cannot guarantee
that a blocking host callback will return. Quit with `q`.

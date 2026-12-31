# CVM debugger user guide

Use `cvmdbg` to debug C programs or inspect raw CVM1 and CVM2 images.
For a local session the debugger executes the same interpreter as `cvm`.
For a remote session `cvmagent` runs that interpreter and the debugger
keeps the source, symbols, expressions and terminal on your development host.

[First session](#first-session) · [Console view](#console-view) ·
[Execution](#execution) · [Breakpoints](#breakpoints) ·
[Variables](#variables-and-frames) · [Watches](#watchpoints) ·
[Bytecode](#instruction-debugging) · [Devices](#simulated-devices) ·
[Events](#inject-and-inspect-events) · [Scripts](#scripted-sessions-and-guest-io) ·
[Remote debugging](#remote-debugging) · [Troubleshooting](#troubleshooting)

## First session

From the repository root, run `scripts/setup release`, then enter `build`
in the project shell. Exit that shell to return to the repository root.
A Release build of the tools can still compile a guest with debug information.

```sh
bin/cvmcc -g tests/debug/source.c -o build/add.cvm
bin/cvmdbg build/add.cvm
```

The [example](../tests/debug/source.c) passes 4 to a function that adds
a file-local variable initialized to 3. At the prompt try this sequence.

```text
list
break add if n == 4
continue
args
bt
up
locals
down
until 5
print value
set value = value + 1
finish
continue
quit
```

The first stop is at entry to `add`. The argument `n` is 4 and the caller's
local `x` is 4. Line 5 is the return statement, so `value` is now 7.
Changing it to 8 before the return changes the final result to 8.
`finish` stops in the caller immediately after the call, before the caller
necessarily stores the return value. The edit affects only this session.

## Build and launch

```text
cvmdbg [--tui] [--target NAME] [--console stdio|uart]
       [--input FILE] [-x COMMANDS] [--remote TX RX [--timeout MS]] IMAGE
cvmdbg --help
```

Put options before the image. Use `help` inside the debugger and
`quit` or `q` to exit. EOF also ends a session.

- `-g` selects `-O0` and creates `build/add.cvmd` alongside `build/add.cvm`.
  For an executable without the .cvm suffix the driver appends .cvmd.
  Use `-g -O1` to debug with temporary optimization. Removed instructions
  leave some lines without a breakpoint location. Use the default `-g`
  for predictable stepping. `-g -O2` is unsupported. Normal builds default to `-O2`.
- For separate compilation, use `-g` on every compile **and** the link.
  Objects built without locations remain instruction-only. Keep the
  [debug map](compiler.md#debug-builds) and sources on the development host.
- Launch from the same directory used for compilation. Keep the original
  paths and source revision. The debugger checks the executable checksum
  and instruction count. It cannot detect source changes yielding identical
  bytecode. Only open trusted debug maps.
- `--target vm` is the default. Local simulation also supports `sim`,
  `sim-f446re`, `sim-feather` and `sim-pico2`. The UART console requires a simulator.
  In remote mode configure any simulation on the agent.
- `--input` supplies guest bytes and `-x` reads debugger commands from a file.
  See [stream routing](#scripted-sessions-and-guest-io) for details.

```sh
bin/cvmcc -g -c tests/debug/source.c -o build/add.cvo
bin/cvmcc -g build/add.cvo -o build/add.cvm
bin/cvmdbg --tui build/add.cvm
```

## Console view

`--tui` uses an ANSI alternate screen. At each prompt it measures the terminal,
opens the selected frame’s source file and centers the current line when
possible. The lower third scrolls independently for commands and diagnostics.
At 64 columns or more, the right pane shows locals, arguments and the call
stack. Try `break add`, `c`, `up` and `down` to inspect both frames. Aggregate
previews show addresses. Use `p name` to expand one. At the declaration PC
the preview flags the declaration. This does not track all uninitialized reads.
Below 12 terminal rows use the command prompt alone. Without a terminal size
report the debugger uses `COLUMNS` and `LINES` or 100 by 24. The buffer holds
up to 512 columns and 256 panel rows. No curses library is required.

Use `history` for the last 32 commands, `!!` to repeat and `!2` to replay
entry 2. Replaying an edit or execution command repeats its side effects.
Use `complete ste` for a list of command names beginning with ste.

```text
 CVM   paused     pc 24       frame 0       main
 tests/debug/source.c
        8 | int main(void) {
        9 |   int x = 4;
*>     10 |   x = add(x);
       11 |   return x;
       12 | }
```

`>` marks the selected line. `*` marks a line with a breakpoint, including
disabled breakpoints. The panel follows frame selection. It clips long
lines and substitutes question marks for non-ASCII cells. Use `list` for
full lines, `screen` for a plain snapshot, or redirect guest stdout to a
file to keep arbitrary guest output off the terminal. Quit to restore the
original screen. The [buffer API](../src/debugger/screen.h) separates
building the view from printing it.

## Execution

The initial stop is before the entry instruction. A PC is an instruction
index. A RAM address is a byte offset. Numeric command arguments accept
decimal, hexadecimal with `0x` and octal with a leading zero.

| Command | Action |
| --- | --- |
| `where` | Show the active PC, source location when known, instruction, operands and terminal status. |
| `list [location]` | Show nearby source at the selected frame, function, file:line or PC. A bare number here means PC. |
| `info functions` | List function entries and mapped locations. |
| `step`, `s` | Follow a mapped line into calls. Without a mapping, execute one instruction. |
| `next [limit]`, `n` | Follow a mapped line over calls, or step one instruction over a call without a mapping. |
| `stepi`, `si` | Execute exactly one VM instruction. |
| `nexti [limit]`, `ni` | Step one VM instruction, running through a call at the current depth. |
| `finish` | Run to the caller, or to halt in the outermost function. |
| `until @42` | Run to mapped PC 42 at this depth or shallower. Studio uses this for Run to cursor. |
| `until 10`, `until source.c:10` | Run to the first mapped instruction of that line at this depth or shallower. |
| `continue [limit]`, `c` | Resume from this PC. A breakpoint at the current PC is skipped once. |
| `restart` | Clear RAM, restore initial data, reset simulated devices and pause at entry. |
| `run` | Restart and continue, honoring an entry breakpoint. |
| Ctrl-C | Request a stop between instructions or remote batches. Blocking I/O can delay it. |

Instructions for one C line may cover several statements. Loops can stop
again on the same line. Function entry can precede parameter copies.
Switch to `si` to see exact instruction boundaries. Execution controls
respect watches, traps and instruction limits. The default budget is
10,000,000 instructions. Use `c 1000` to bound a suspected infinite loop.
After a halt or trap use `restart` or `run` to execute again. Both keep
breakpoints, counters and watches. Neither rewinds external streams.

## Breakpoints

```text
break main
break source.c:10
tbreak add if n == 4
info breakpoints
disable 2
enable 2
delete #2
```

Use `break LOCATION [if EXPR]` or its one-shot form `tbreak`. A location
is a function, an executable file:line or a PC. Use a recorded path to
disambiguate basenames. Command locations cannot contain whitespace.
For ambiguous names use `info functions` and the numeric PC.

The debugger assigns IDs 1 through 255. Reusing a PC replaces the stop
and resets its hit count. A false condition continues without incrementing
the count. A condition error stops for inspection. A temporary breakpoint
is removed on its first true hit. `delete #2` selects an ID, while
`delete 2` selects PC 2. `delete add` resolves a function name.

## Variables and frames

| Command | Meaning |
| --- | --- |
| `bt` | Show the active function and each caller at its call site. |
| `frame [N]` | Report or select a frame. Frame 0 is active. |
| `up`, `down` | Select the caller or the next younger frame. |
| `args`, `locals`, `globals` | Display parameters, visible locals or global and current-unit static data. |
| `print EXPR`, `p EXPR` | Evaluate a value in the selected frame. |
| `ptype EXPR` | Show the resolved type layout. Typedef aliases and original tag names are not retained. |
| `set LVALUE = EXPR` | Store a scalar into checked guest RAM using its declared width. |

Frame selection affects source listing and expressions. Execution returns
selection to frame zero. `where`, `regs` and execution always use the active
machine. The innermost visible declaration wins. At a declaration a local
may still contain prior RAM contents. Step past its initializer first.
At function entry incoming arguments can still reside in registers. Step
into the body before assigning to them.

### Expressions and aggregate layout

```sh
bin/cvmcc -g tests/debug/values.c -o build/values.cvm
bin/cvmdbg build/values.cvm
```

```text
until 9
locals
ptype pair
p array[1] + p->b
p *(&x)
p (x & 4) != 0
set x = array[2] + 5
until 11
p pair.a
p x
continue
```

In [this example](../tests/debug/values.c), the first sum gives 13.
The inner `x` is 7. Setting it to 11 changes `pair.a`. At line 11 the
outer `x` is 1 again and the program returns 12.

The expression language covers integer literals, parentheses, unary
`+ - ! ~ & *`, arithmetic, shifts, bitwise operations, comparisons,
short-circuit `&&` and `||`, indexing, `.`, `->` and casts to `int *` or
`unsigned int *`. Dereferencing reads RAM only. The evaluator rejects
null, out-of-range and MMIO accesses. Use the device commands for simulated
peripherals. You can [display floating values and set them to numeric
literals](floating-point.md#printing-input-and-debugging).
No function calls, increments, floating arithmetic, general casts
or assignment inside expressions are supported. The evaluator uses VM
word arithmetic and implements a subset of C conversions. Large or deeply
nested aggregates are abbreviated. Watches observe guest instructions,
so a debugger edit itself does not trigger one.

## Watchpoints

Stop after a successful access. A watch reports the instruction responsible,
the overlapping byte range and, for writes, the first changed byte or that
the bytes were unchanged. Zero-length accesses and failed writes do not stop.

| Command | Meaning |
| --- | --- |
| `watch x` or `watch 16 4` | Replace the primary watch with a RAM write watch. |
| `addwatch x` | Add another write watch, including writes of the same value. |
| `rwatch x` | Add a read watch for LOAD, COPY source or PUTS. |
| `cwatch x` | Add a write watch that stops only when bytes change. |
| `watch event [kind [source]]` | Replace the primary watch with a simulator delivery filter. |
| `watch 0x40020014 4` | Replace the primary watch with the simulated GPIO output watch. |
| `info watches` | Show slot IDs, mode letters (w, r, c, e), addresses and lengths. |
| `unwatch [ID]` | Clear one slot or all slots when no ID is supplied. |

Each RAM watch accepts an address and byte count or one object expression
without spaces, such as `pair.a`. Use the primary slot plus up to 15
additional RAM watches. Object addresses are captured once. Watches resolved
to automatic storage expire at the mapped scope end, frame return or restart.
Numeric watches persist until explicitly cleared.
For example, open `build/add.cvm` and try the following.

```text
until 10
watch x
rwatch total
info watches
continue
continue
print x
unwatch
continue
```

The first stop reads `total` inside `add`. The second writes 7 to `x`.

## Instruction debugging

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

Use `disasm [PC [count]]` to decode instructions without executing them.
`regs` reports depth, stack pointer, live registers and staged arguments.
`mem offset count` displays raw RAM in hex. Decode multi-byte words
little-endian. The PC on a trap identifies the failing instruction.
Mapped traps also display a symbolic backtrace.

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
call or STORE. GPIO and event watches occupy the primary slot.
It inspects simulator state without issuing an extra MMIO read. The `mem`
command stays within RAM. Restart resets the devices and preserves the watch.

See the [simulation lab](simulation.md) for `controls`,
`control ADDRESS NAME VALUE`, `display`, replay and screen capture.
The source sidebar includes simulation state when space permits.

Start the thermometer with `--target sim-pico2 --tmp102 23 --ssd1306=0x3d`.
Use `temperature -5` for whole degrees or `control 0x48 temperature16 -81`
for −5.0625 °C. The shortcut selects TMP102 when both sensors are attached.
Use explicit controls to select the other sensor.

Start with `--target sim-feather --emc2101 23` to attach the
[virtual temperature sensor](peripherals.md). Use `devices` to list models,
then `temperature -5` while paused to change the next sample. The range
is −64 to 127 whole degrees Celsius. Restart restores the launch value.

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

## Remote debugging

The first transport uses separate binary streams between two processes.
The target owns execution. The development host owns source files, the
matching image and map, the command parser and the console view. Both
sides must load the same image. Only the host needs the map.

### Try a session on Linux

Run these commands from the repository root in one shell. Redirection
order matters because opening a named pipe waits for its peer.

```sh
bin/cvmcc -g tests/debug/source.c -o build/add.cvm
pipes=$(mktemp -d build/debug.XXXXXXXX)
mkfifo "$pipes/tx" "$pipes/rx"
bin/cvmagent build/add.cvm <"$pipes/tx" >"$pipes/rx" &
agent=$!
bin/cvmdbg --remote "$pipes/tx" "$pipes/rx" build/add.cvm
```

At the debugger prompt enter the following commands.

```text
until 10
set x = 9
watch x
continue
print x
unwatch
continue
quit
```

The remote guest passes 9 to `add`, stores 12 and returns 12. After
quitting, finish in the same shell.

```sh
wait "$agent"
rm "$pipes/tx" "$pipes/rx"
rmdir "$pipes"
```

`TX` carries requests from the debugger to the agent. `RX` carries replies.
Use dedicated binary endpoints. Never use source, image or log files as
transport paths. The agent uses stdin and stdout exclusively for protocol
traffic. Guest I/O travels inside the protocol, keeping `--input`, `-x`
and debugger stdout behavior consistent with local mode. You can also add
`--tui` to the debugger command.

The agent defaults to a plain VM. For simulated peripherals add
`--target sim-feather --emc2101 23 --ssd1306` and optionally `--replay FILE`
to **cvmagent**. Its native UART output is disabled to keep protocol bytes
separate. Interactive model controls remain local. Remote memory updates
include event records and I²C receives. The transport assumes a trusted,
ordered, reliable link. It has no authentication, retries, device discovery,
a firmware loader or automatic reconnection. Do not expose it to untrusted peers. For a physical Pico 2 use
[Studio USB debugging](studio.md#source-debugging-over-usb). Studio owns
the serial port. Its internal `--studio --studio-usb` invocation exchanges
bounded hexadecimal usb-read and usb-write records with the worker
while the board uses binary DBG1. The same source maps, evaluation and
breakpoint logic are used for both transports.

On POSIX hosts both endpoints must already exist. Use named pipes or a
configured serial device. A regular file cannot be used for transmission.
The default idle timeout is five seconds. For slower targets use
`--remote TX RX --timeout 15000` (milliseconds, 1 to 600000). The deadline
applies to a blocked transfer, not the whole run or a guest input prompt.
A timeout, disconnect or invalid reply ends the session with status 125.
Restart the agent and reconnect with the same image. Retrying an instruction
could repeat a device write. Hosts without poll use blocking streams only.

### How execution stays synchronized

The client validates the protocol version and image checksum and checks
the target RAM, register and frame limits against its local capacity.
The agent reports changed RAM ranges, active registers, frames, PC and
status. A scalar edit reaches the target before execution resumes.
Continue sends at most 256 instructions and 32 enabled breakpoint PCs
per batch. A breakpoint returns control for host-side condition evaluation.
Watches, stepping and larger breakpoint sets use single-instruction
requests. Ctrl-C can therefore take a batch and transport latency to stop.

The portable [agent API](../src/debugger/agent.h) accepts a caller-owned
VM, image and byte-stream callbacks for read, write and flush. It has no
filesystem or heap dependency. The [hosted launcher](../src/agent.c)
loads a file and adapts standard streams. See the
[wire protocol](debug-protocol.md) when writing a board adapter.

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

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Only PCs appear | Rebuild every object and link with `-g`. Keep the companion beside the exact executable. |
| Source unavailable | Check your working directory and the recorded file path. Use `info functions` and `disasm` to continue. |
| Cannot set a line breakpoint | Pick an executable line. A comment, brace or unused declaration may have no instructions. |
| Variable unavailable or unexpected | Check `frame`, lexical scope and whether the initializer has executed. Use `args` for incoming values. |
| An image traps on a native call | Launch locally with the appropriate simulator profile. The plain VM has no peripheral bindings. |
| Instruction limit reached | Inspect `bt` and `where`, then use `c` with a larger budget if appropriate. |
| No guest input | Use `--input` or put commands in a file with `-x`. Restart does not rewind guest input. |
| Terminal shows escape sequences | Omit `--tui` and use `screen`. Restore an interrupted terminal with the shell's `reset` utility if needed. |
| Remote session blocks at startup | Confirm both FIFO endpoints, redirection order and agent process. If the link fails, restart both sides. |
| Invalid script | Check the first failing command on stderr. Use one command per line, under 255 bytes. |

## Regression tests

The [source sessions](../tests/debug/source.sh), [remote sessions](../tests/debug/remote.sh)
and [simulator sessions](../tests/hal/debugger.sh) are runnable examples.
In the project shell, run `build test-binaries` followed by
`ctest -L debugger --output-on-failure`. The `source` and `remote` labels select smaller suites.

## Rebuilds and simultaneous stops

After a successful non-debug link, the driver removes a previous CVMD1
companion at that output path, even if the executable bytes did not change.
When copying an image manually, replace its map too. A watchpoint and
a breakpoint on the following PC can both fire at the same stop. This
counts the breakpoint hit and consumes a matching temporary breakpoint.

## Desktop session

The [Tk workspace](studio.md#desktop-quick-start) uses `cvmdbg --studio`
with a local simulator and the existing command language on stdin.
This mode is exclusive with `--tui`, `-x` and `--remote`. Guest stdout
remains separate. Ordinary debugger text stays on stderr. At entry and
after every command that returns to the prompt, stderr also carries
lines starting with ASCII record separator (0x1e), followed by these fields.

| Record | Payload |
| --- | --- |
| `at` | Selected PC, line number and remaining path, with zero and an empty path for unmapped code |
| `frame` | One stack entry with a selection marker, frame index, PC, function and source |
| `point` | Accepted breakpoint ID, enabled state, PC, hit count and condition |
| `probe` | Value of a Studio `observe expression` request, or unavailable |
| `input` | Device address, input name, current value, minimum, maximum and unit |
| `applied` | Acknowledged simulator session command |
| `local` | One argument or local preview per line |
| `led` | Logical board LED state, on or off |
| `board` | Virtual milliseconds, pending event count and GPIO output word in decimal |
| `temperature` | EMC2101 whole degrees Celsius. TMP102 uses the input record for temperature16 |
| `oled` | 2048 hex digits, row-major visible pixels, most significant bit first |
| `ready` | paused, halted or trapped |

Use `observe expression` up to sixteen times and `unobserve` to clear the list.
These commands apply only to Studio sessions. Local debugging also accepts
`--ram BYTES`, `--registers WORDS` and `--frames COUNT` within host limits.

Device records depend on the profile and attached models. Read through
`ready` before sending another command. EOF ends the session. This is
a local adapter for matching SDK versions. The remote wire protocol
is unchanged.

## Fixed-point values

At a stop, enter `fixed 16 temperature` to interpret an integer expression
as a signed word with 16 fractional bits. The count ranges from 0 through
31. Example output for a raw value of 1556480 is
`0x0017c000 Q16.16 23.7500`. The debugger prints the exact decimal value
with at least four fractional digits. Expression evaluation follows the
normal integer rules. The display does not change the program or evaluate
guest functions. The scale is explicit because a fixed_t has the same
representation as int.

In Studio, select **Debug → Add fixed-point watch…**. Enter an expression
and a fractional bit count. The Watches tab refreshes the value at stops,
including after a frame change. Use **Clear expressions** to remove the
watches. The Studio command field accepts `observeq 16 temperature`.

### Inspect an OLED framebuffer

Studio's [framebuffer inspector](graphics.md#inspect-a-drawing-before-transfer)
uses typed global symbols from the graphics archive. The compiler's
`-gdata` option preserves exported C data descriptions without source
stepping through optimized library code. The linker writes them to the
normal debug map when linking with `-g`. Studio reads a bounded 1,024-byte
canvas from the debugger's existing local or USB memory mirror at stops.
No additional target connection or monitor memory is needed.

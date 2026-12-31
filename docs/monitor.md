# Resident monitor development

The portable command interpreter in [monitor.h](../src/monitor/monitor.h)
uses caller-owned storage and no operating system or heap. Zero a Monitor,
assign its dispatch callback and context, and supply one byte at a time with
`mon_feed`. A callback receives up to five tokens, valid only during the call.
The verb is uppercase. Arguments preserve case. Use spaces or tabs between
tokens. CR, LF and CRLF delimit commands. Empty lines have no effect.
A malformed or overlong line (more than 639 bytes) is discarded through the
delimiter, so a truncated prefix cannot execute. Drop partial input on disconnect.

This is the hosted development path for the [Pico 2 roadmap](roadmap.md).
For USB deployment see the [Pico 2 firmware guide](pico2.md).

## Hosted shell

Build with CMake and start `bin/cvmmon`. Type `HELP` for commands, `INFO` for
the hosted firmware version and image limit, `MEM` for execution budgets,
and `QUIT` to disconnect. Use `--batch` to suppress the banner and prompts
when feeding a script. EOF drops any unterminated command. Errors start with
`ERR` and the next complete line can still be processed.

## Simulated flash

Use `cvmmon --flash lab.flash` in a trusted writable folder to retain two
named applications between sessions. Without it the directory is volatile.
`DIR` shows names, byte counts and the optional startup selection.
If HELP advertises CHECKSUM, `CHECKSUM name` returns the unsigned decimal
32-bit upload checksum of an installed slot. It is a build comparison aid,
not proof of authenticity. Older firmware still supports VERIFY.
`AUTORUN name` selects an installed app, `AUTORUN -` disables startup, and
`DELETE name` frees a slot and clears its selection. Names are case sensitive,
1–31 ASCII letters, digits, underscores or hyphens. A single hyphen is reserved.

One writer owns the sidecar lock until exit. The host replaces a checksummed
little-endian snapshot via a sibling temporary file. An abandoned temporary
file is ignored. A broken snapshot fails closed. Back it up before choosing
a new flash path. This models process interruption, not physical flash wear
or power-loss durability.

## Load and verify

Run `LOAD demo build/demo.cvm` with a local path without spaces. Then use
`VERIFY demo` to check the stored image. The host uses the Pico 2 simulator
with TMP102 at 25 °C and SSD1306 at 0x3c. Guest filesystem access is off.
The VM checks the image and service bindings against 128 KiB of linear RAM,
2,048 registers and 256 frames. Runtime checks remain necessary.

For a binary-clean, trusted stream use `XMODEM demo 176` with the exact
unpadded byte length, a single LF and a sender using 128-byte CRC blocks.
Wait for C before sending. This synchronous terminal operation owns the stream
through EOT, cancellation or disconnect. Use the chunk protocol for automation.
The host terminal must already be raw for binary transfers.

For staged upload send `BEGIN name size checksum`, then `WRITE offset hex`
in order (up to 256 bytes per line), then `COMMIT`. Numbers are unsigned
decimal. Use the 32-bit FNV-1a image fingerprint from checksum.h. CANCEL or
disconnect discards staging. A failed commit leaves the existing app intact.
The fingerprint detects accidental changes and does not authenticate a guest.

## Execution and console

From the checkout root, try the following after building the suite.

```sh
bin/cvmcc examples/counter/main.c examples/counter/counter.c -o build/demo.cvm
bin/cvmmon --flash build/board.flash
```

```text
LOAD demo build/demo.cvm
RUN demo
STATUS
CONSOLE
AUTORUN demo
QUIT
```

RUN verifies and starts a fresh guest. STATUS reports its name, state, PC,
result, unread and dropped byte counts, and any trap. Use PAUSE, CONTINUE
and STOP during execution. RESTART runs the last selected name again.
RESET clears execution and console state. REBOOT also tries the startup
selection. Use `--recovery` to bypass automatic launch at process startup.
DEVICES describes the simulated peripherals. Stop before modifying slots.

The adapter checks for commands between slices of at most 256 instructions.
A slice cannot preempt a native callback. Disconnect ends the session.
Use `INPUT 410a` before RUN to queue A and newline. Empty input returns EOF.
Up to 512 input bytes and 4096 output bytes fit. Excess output returns a
write error and increments the drop count. CONSOLE drains the raw output
then prints OK. READ drains up to 256 bytes encoded as hexadecimal.
A new run discards unread output. No guest callback waits for a terminal.

## Command-line client

The SDK includes a Python 3.8+ standard-library client. On Windows use
`python path/to/bin/cvmctl`. Each invocation owns one hosted peer and opens
`cvmmon.flash` in the current directory by default. Pass `--flash PATH`
before the command to choose another store. The client starts in recovery
mode so inspecting or replacing a startup image cannot run it by accident.

```sh
bin/cvmctl info
bin/cvmctl upload build/demo.cvm demo
bin/cvmctl list
bin/cvmctl verify demo
bin/cvmctl run demo
bin/cvmctl shell
```

RUN (also CONSOLE) streams output to stdout and reports VM status on stderr.
The default run deadline is 30 seconds. Use `--timeout SECONDS` to change it.
A normal halt succeeds even for a nonzero guest result. A trap or dropped
output fails the command. Use `shell` for multiple commands on the same live
VM. Try RUN, PAUSE, STATUS, CONTINUE, STOP and QUIT there. INPUT accepts hex.
CONSOLE in the shell drains a single chunk. Files may have spaces when
uploaded through the client with a separate simple application name.

## MON1 protocol

Start `cvmmon --protocol --recovery --flash PATH` over trusted local pipes.
One controller sends one LF-terminated printable ASCII request at a time.
The first token is `MON1:id` followed by an uppercase command and up to
three arguments separated by spaces. Use strictly increasing decimal IDs
from 1 to 4294967295. Limit the line to 639 bytes before LF. All numbers
in the control grammar are decimal. Serialized image words are little-endian.

Replies contain the same tag, OK or ERR, and the hexadecimal encoding of
the response text, followed by LF. Reject an unexpected ID. Invalid framing
uses ID zero. For example `MON1:1 DIR` on empty storage returns
`MON1:1 OK 454e44`. READ carries console data as DATA followed by a space
and hexadecimal bytes. This keeps guest bytes out of the framing.
LOAD, XMODEM and raw CONSOLE are terminal-only. Disconnect with EOF.

Within one connection repeating the latest ID and tokens returns the cached
reply without repeating a side effect. Older IDs and conflicting reuse fail.
The client waits five seconds per reply, then disconnects. After reconnecting,
inspect DIR and STATUS before retrying. A disconnected guest stops and
uncommitted bytes disappear. Persistence covers installed images only.

## Debug an installed application

In cvmmon or cvmctl shell start `DEBUG demo` to pause before the first
instruction. STEP executes one instruction. STATUS reports the PC.
REGS lists the current frame's registers in hex, up to 32 at a time.
`REGS 32` starts the next page. While paused, set one instruction
breakpoint with `BREAK 12`, or clear it with `BREAK 0`. CONTINUE executes
until the next hit, halt, trap or pause. Use STOP to release a paused guest.

For source debugging, give the [DBG1 agent](debug-protocol.md) exclusive
ownership of the hosted peer. Keep the identical debug image and symbols
on the desktop. From the root on Linux with a fresh build directory for
the pipes, run the following commands in one shell.

```sh
bin/cvmcc -g examples/counter/main.c examples/counter/counter.c -o build/demo.cvm
bin/cvmctl --flash build/board.flash upload build/demo.cvm demo
pipes=$(mktemp -d)
mkfifo "$pipes/request" "$pipes/reply"
bin/cvmmon --flash build/board.flash --agent demo <"$pipes/request" >"$pipes/reply" &
bin/cvmdbg --remote "$pipes/request" "$pipes/reply" build/demo.cvm
wait
rm "$pipes/request" "$pipes/reply"
rmdir "$pipes"
```

Try `break counter.c:6`, `continue`, `globals` and `quit`. The debugger
checks the image fingerprint before using local symbols. The agent starts
a fresh session even with autorun set. Disconnect terminates it and releases
the flash lock. Reopen the monitor to resume control. DBG1 and MON1 run in
separate sessions on the host, without interleaving bytes.

## Pico 2 source sessions

The physical endpoint advertises `DBG1` in INFO. Studio checks this before
staging a RAM image with MON1. It then sends the standalone ASCII line
`DBG1` terminated by LF. An idle board with a verified RAM image switches
to the [binary agent](debug-protocol.md). Q or USB disconnect releases
the session and resets the guest devices. Use SYNC before resuming MON1.
See the [physical debugging walkthrough](pico2.md#debug-blink-on-a-physical-pico-2).

## Studio

Choose **Developer Tools → Simulated Device Monitor**. Studio starts a local peer in recovery
mode and shows the path of its private simulated flash. The peer defaults
to OLED address 0x3c. Use `--ssd1306=0x3d` with cvmmon or cvmctl to match the thermometer
project. Studio selects that address when the project is open before connecting.
See the [walkthrough](studio.md#simulated-device-monitor) for the complete workflow.

The protocol client and Tk adapter are separate. A worker serializes calls
to the same client as cvmctl. Compilation uses the normal Studio build job.
Only a successful fresh build triggers upload. Closing the window disconnects
the peer. The desktop simulator, DBG1 and hosted monitor use independent
sessions. No physical device is probed or programmed.

## CELL1 volatile execution

With an idle CELL1 monitor, RESET once, then BEGIN and WRITE a complete
checksummed image. Instead of COMMIT, issue **CELL prefix RUN** or
**CELL prefix DEBUG**. The decimal prefix must be zero initially and
then match the previous initial data size. The client checks that the
old data, instructions and wide operands form unchanged prefixes.
The target verifies the image before initializing only appended data.
A failed admission leaves committed RAM intact. CANCEL the failed upload.
No active guest may be replaced. RESET before ordinary transfers.

DEBUG starts paused. Use STEP, BREAK, CONTINUE, STATUS and READ.
LOCAL offset reads one little-endian word at the given positive byte
distance below SP in the paused interactive stack. REGS provides depth
and PC. On USB use sequenced MON1 requests so a duplicate acknowledgement
does not execute a second entry. No new flash layout or guest opcode is used.

### GWORD1 persistent inspection

INFO advertises GWORD1 when **GWORD offset** is available. During a paused
CELL1 session this reads an aligned little-endian word from the retained
guest data region at a byte offset of at least 16. The complete word must
fit below the retained boundary. The result is unsigned decimal. Running
sessions, stack offsets, header offsets and misaligned words are rejected.
Older CELL1 monitors retain local inspection and stepping.

### GVALUE1 retained integer inspection

For a completed or trapped CELL, **GVALUE offset** returns one unsigned
decimal word from retained VM data. The offset must be aligned, at least
16 and leave four bytes inside the retained prefix. Running, paused,
reset and ordinary program sessions reject this request. **GWORD** remains
pause-only. Check INFO for GVALUE1 before using GVALUE on a physical board.

## Optional SCAN1 discovery

`SCAN` is an explicit idle-only MON1 request. A successful response begins
with `I2C0` followed by zero or more space-separated two-digit hexadecimal
addresses in ascending order. A held line is an error, not an empty result.
Running, paused and retained Interactive sessions block the request.
The hosted Pico model enumerates its modeled bus. The physical implementation
uses address-only probes. See [limitations and wiring](pico2.md#scan-i²c-bus).
`DEVICES` remains a passive capability query.

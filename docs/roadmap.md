# CVM roadmap for Feather, resident monitor and IDE

The first release should let a user open a C example, run it on Linux,
connect a [Feather RP2350](embedded.md) over USB, upload the **same image**
and stop at a source breakpoint. After a one-time firmware installation,
changing a guest program should require only a new application upload.

This is a development plan. The identifiers below name proposed review
units. They are independent of GitHub PR numbers.

## Starting point and sequence

Today [cvmcc](user-guide.md) builds guest images, [cvm](vm.md) runs them
and [cvmdbg](debugger.md) provides console source debugging. The
[HAL](hal.md) has Linux simulations and the [debug agent](debug-protocol.md)
can control a plain VM over a byte stream. No Feather backend or application
loader ships yet.

| Milestone | Depends on | What a user can demonstrate |
| --- | --- | --- |
| P1–P3 | Existing compiler, VM and HAL | Run an embedded image and use real peripherals on Arm |
| P4 | P2–P3 | Repeat with identical bytecode on RISC-V |
| M1–M2 | Host tests can start immediately. USB needs P2. | Identify the board and run a RAM upload |
| M3–M4 | M2 and P3 | Recover from a failed update and debug on hardware |
| I1–I2 | Existing host tools, then P1 | Edit, build, run and debug on Linux |
| I3 | I2 and M4 | Switch between simulation and the board from the IDE |

Keep each step independently testable. The simulator, protocol tests and
editor can advance while hardware is in transit. Preserve the default
host build without requiring a board SDK, GUI toolkit or connected device.

## Feather port

### P1 — Board contract and simulation

Add an opt-in Feather simulator profile to both the runner and debugger.
Use the [board connections](embedded.md#board-connections) and keep the
existing logical device IDs stable. Document which devices are optional.
Model device behavior rather than processor timing. Keep simulated inputs
deterministic so small CTest cases can reproduce a failure.

**Acceptance.** Compile [board.c](../examples/hal/board.c) once. On a fresh
Feather simulation expect `LED on` and `no button`. Check a second toggle,
unavailable services, event overflow and independence of two VM instances.
Run the existing Pico 2 and F446RE profile tests unchanged.

### P2 — First Arm firmware

Create a separate native firmware build using the [Pico C/C++ SDK](https://github.com/raspberrypi/pico-sdk)
and its Feather board definition. Record the SDK revision, compiler and
linker flags. Generate a flashable UF2, ELF with native symbols and linker
map. Build the portable interpreter as C89. Keep startup, SDK code, clocks
and serial callbacks in the platform layer. Run on one Cortex-M33 core
with static buffers and a linked counter image. Document the USB bootloader
recovery procedure and optional SWD workflow for the tested board revision.

**Acceptance.** Boot without a debugger attached, observe `counter ok`
over UART and check the result word. Force the register exhaustion test.
Verify flash placement and record native stack headroom before choosing
the upload buffer size. Add a firmware cross-build job separate from
the existing Cortex-M4 object compile check.

### P3 — HAL and peripheral examples

Register the LED, timer and console first. Add I²C using a documented
STEMMA QT sensor with a known identity register, then SPI loopback and
UART. Keep interrupt handlers native and post bounded events to the HAL
queue. Define pin ownership, timeouts and reset behavior in each driver.
Use short guest C examples shared by simulation and hardware.

**Acceptance.** Compare LED states and sensor reads, unplug the sensor,
exercise a bus timeout and check queue overflow. A stopped guest must
leave the monitor usable. Record which device state survives guest restart.

### P4 — RISC-V comparison

Build a separate native firmware using Hazard3. Keep the guest compiler,
application bytes, resource limits and HAL contract fixed. Avoid permanent
board configuration changes. Record the architecture in every test log.

**Acceptance.** Run the same counter, HAL fixtures, trap cases and
[benchmarks](benchmarks.md) on Linux, Arm and RISC-V. Compare full 32-bit
results, output, traps and image checksums. Report timing and memory
separately. Repeat monitor and debugger tests on both CPUs once available.

## Resident VM monitor

The monitor is native firmware that owns the application slots, transport,
VM buffers and device bindings. It remains available when the guest exits
or traps. The host owns builds, source files, symbols and project settings.
Use a trusted local USB connection for the first release. Keep monitor
code out of application images and grant guests only declared HAL services.

### M1 — Protocol and command-line client

Write a versioned wire specification and a host reference peer before
adding USB. Implement a small CLI usable from scripts and the IDE. The
following operations are proposals, not current shell commands.

| Operation | Required behavior |
| --- | --- |
| Discover and identify | Return board ID, CPU, firmware and protocol versions, image formats, HAL services, memory limits and maximum upload size. |
| Inspect and select | List valid images, their lengths and checksums, active image and last stop reason. |
| Begin, write, commit, cancel | Transfer bounded chunks with offsets. Reject out-of-range or inconsistent chunks and incomplete commits. |
| Start, pause, resume, stop, restart | Report execution state, result or trap. Reject transitions that are invalid for the current state. |
| Console and debug | Carry binary guest I/O and debugging independently from control traffic. |

Define framing, byte order, length limits, request IDs, error codes and
timeouts. Permit a single controlling client. Distinguish a repeated
request from a new run. After a lost reply query state before retrying
a command with side effects. Checksums detect accidental corruption.
They provide no authentication.

**Acceptance.** Use a Linux loopback peer to test fragmented frames,
invalid versions, bad lengths, duplicate writes, dropped replies,
disconnects and binary console data. Verify that no partial image runs.

### M2 — USB transport and RAM execution

Use USB CDC for the first transport. Keep diagnostic text off the framed
stream. Stage a complete application in bounded RAM separate from VM
buffers. Check length, checksum, image format, resource limits and required
bindings. Initialize a fresh session with `cvm_start_host` and run
`cvm_verify` before execution. Keep runtime checks enabled.

Run bounded [instruction slices](../src/debug.h) and service control traffic
between slices. Bound driver calls too. A slice cannot interrupt a blocked
native callback. Specify console backpressure and a guest input policy
that keeps Stop responsive. On disconnect, pause at a safe boundary,
release device outputs according to board policy and return to an idle
monitor on recovery. Discard unfinished uploads.

**Acceptance.** Upload two different images without reflashing firmware.
Stop an infinite loop and recover from a guest trap without resetting the
board. Measure worst observed Stop latency under heavy console traffic.
Reject an oversized upload and reconnect after cable removal.

### M3 — Persistent application storage

Reserve separate flash regions for firmware, metadata and two application
slots using the measured linker layout. Write only the inactive slot,
verify it, then commit its selection using recoverable metadata. Follow
the SDK's flash programming constraints while executing from flash.
Keep the last valid image available. Enter monitor-only mode when no
image validates or the user requests recovery. Make automatic launch
opt-in and provide a way to bypass it after a failing application.

**Acceptance.** Simulate interruption at each erase, write and commit
boundary. Repeat representative power-loss tests on hardware. The board
must boot the last valid selection or enter recovery. Demonstrate rollback
and recovery through the board's ROM bootloader.

### M4 — Guest debugging over the monitor

Adapt the existing [DBG1 agent](debug-protocol.md) to a dedicated logical
channel. Define how the monitor passes exclusive VM ownership to the
agent and regains it on detach. Start with a fresh debug session. DBG1
resets the guest and currently supports only the plain VM. Preserve that
behavior for existing clients. Negotiate a versioned extension for host
bindings and changes to guest RAM made by native services, including event
delivery. Keep breakpoint evaluation on the desktop.

**Acceptance.** Check image identity before using the local debug map.
Compare scripted local and remote stops, caller locals, watches, edits
and traps. Exercise a HAL operation that changes RAM. On a broken stream
end the session, report the fault and reconnect without replaying a write.

## Integrated development environment

### I1 — Console workspace

Extend the existing terminal workflow first. Keep the virtual screen
renderer separate from a session API that exposes structured diagnostics,
locations, frames and values. Avoid parsing terminal escapes or duplicating
the interpreter. Provide a source editor, example picker, build log,
clickable or keyboard-selectable diagnostics and separate guest console.
Invoke the installed compiler driver with explicit argument lists. Record
source files, include and library paths, flags and the target profile in
a small documented project file. Support the same build outside the IDE.

**Acceptance.** Open the counter example in a clean checkout, introduce
a syntax error, jump to it, fix it and run. A failed build must never
silently launch a previous image. Exercise paths containing spaces.

### I2 — Simulator and source debugging

Reuse `cvmdbg` commands and source mapping for breakpoints, stepping,
locals, watches and the call stack. Show the selected board, memory limits,
device states and pending events. Keep guest stdout, debugger traffic and
build messages distinct. Provide keyboard access and a narrow terminal
layout. Add focused examples for LED, console, timer and I²C.

**Acceptance.** Stop at a C line, inspect and edit a local, inject an
event and resume. Verify scripted sessions without a physical display.
Reject stale source maps and show disassembly when source is unavailable.

### I3 — One project, two execution targets

Add board discovery, firmware compatibility checks, resource preflight,
upload progress, serial console and remote debug controls through the same
client used by the CLI. Show the selected device identity before upload.
Keep firmware installation separate from routine application deployment.
Offer a clear recovery path on version mismatch, cable loss or a bad image.

**Acceptance.** Run a program in simulation, select the Feather, upload
the exact same image, stop at the same breakpoint and inspect a local.
Reconnect after unplugging the board. Confirm the active image before
continuing. A first-time user should complete this exercise without an
external debug probe.

## Release evidence

Keep host tests in [CTest](../tests/README.md) with separate small example
sources. Make physical-board runs opt-in and label results by board,
revision and CPU. Publish the firmware build instructions, protocol
version, memory map, observed resource peaks, recovery steps and known
limitations with the release. Defer a graphical frontend, multicore
scheduling and additional boards until the end-to-end workflow works.

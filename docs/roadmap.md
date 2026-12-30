# CVM roadmap for peripherals, Pico 2, resident monitor and IDE

The first release should let a user open a C example, run it on Linux,
connect a [Raspberry Pi Pico 2](embedded.md) over USB, upload the **same image**
and stop at a source breakpoint. After a one-time firmware installation,
changing a guest program should require only a new application upload.

**Hardware remains a release requirement.**
Continue host work independently. Keep P2–P4, physical USB, flash recovery
and hardware debugging open until measured on the target. Simulator passes
cannot close those checks.

The first project uses a TMP102 at `0x48` and an SSD1306 at `0x3d`.
Keep the Feather and EMC2101 example as a portability check. Track demand, driver
scope, bus requirements and the ability to verify each device on hardware.

This is a development plan. The identifiers below name proposed review
units. They are independent of GitHub PR numbers.

## Starting point and sequence

Today [cvmcc](user-guide.md) builds guest images, [cvm](vm.md) runs them
and [cvmdbg](debugger.md) provides console source debugging. The
[HAL](hal.md) has Linux simulations and the [debug agent](debug-protocol.md)
can control a plain VM over a byte stream. The [simulation lab](simulation.md) now supports a virtual Pico 2, sensor,
display, scheduled inputs and an offline catalog. [CVM Studio](studio.md)
offers a Tk desktop. The [Pico 2 Arm and RISC-V firmware](pico2.md) and USB loader are ready for board qualification.

Prioritize the peripheral contract and repeatable headless examples before
graphical UI work. The graphical workspace can use the same inputs and
debugger sessions. Hardware bring-up can progress independently.

| Milestone | Depends on | What a user can demonstrate |
| --- | --- | --- |
| D1 and P1 (host implementation available) | Existing HAL | Run a guest driver on a virtual Pico 2 and change a sensor input |
| D2–D3 (host implementation available) | D1 | Handle missing parts and replay a sensor and display project |
| D4 (initial CLI available) | D2–D3 | Validate a project against an offline device catalog |
| P2–P3 | P1, D1, hardware | Run an embedded image and use real peripherals on Arm |
| P4 | P2–P3 | Repeat with identical bytecode on RISC-V |
| M1–M2 | Host tests can start immediately. USB needs P2. | Identify the board and run a RAM upload |
| M3–M4 | M2 and P3 | Recover from a failed update and debug on hardware |
| I1–I2 | Host tools, then P1 and D1–D3 | Edit, build, run and debug in simulation |
| I3 | I2 and M4 | Switch between simulation and the board from the IDE |
| I4 | I3 and D4 | Open a catalog example offline on each supported desktop OS |

Keep each step independently testable. The simulator, protocol tests and
editor can advance while hardware is in transit. Preserve the default
host build without requiring a board SDK, GUI toolkit or connected device.

## Peripheral ecosystem

### D1 — Guest driver and simulator contract (available)

The [first implementation](peripherals.md) separates portable guest code,
the HAL bus and native simulator callbacks. The EMC2101 model and the
existing register bank share an instance-local bus. The SDK installs the
driver archive, headers, simulator library, example and prototype metadata.

**Acceptance.** Run one image under all four local profiles. Change a signed
temperature in the debugger and restart. Check reset, invalid registers,
address conflicts, read-only and write-only devices, detach and isolation.
Physical sensor validation belongs to P3.

### D2 — Recoverable transactions and inspection (available)

Optional [HAL services 15 and 16](peripherals.md#recoverable-transfers)
report status and completed length. The simulator exposes numeric and
boolean controls. The debugger observes partial receives locally and
through DBG1 RAM updates. Hidden physical bus timing remains unverified.

**Acceptance.** Unplug a simulated sensor during polling and recover
without restarting the application. Test partial transfers, out-of-bounds
buffers, timeouts and unchanged legacy behavior. Query an input's unit,
limits and value through the generic interface.

### D3 — Second driver and replayable simulation (available)

The [thermometer project](../examples/simulation/thermometer.json) combines a
temperature sensor with a page-mode SSD1306 model. The virtual clock
drives input changes, disconnects, timeouts, GPIO and posted events.
Compare PBM frames or inspect the display in the debugger.

**Acceptance.** Feed a recorded sequence to a sensor-to-display example.
Compare framebuffer snapshots and guest output across repeated headless
runs. Reset and run a second independent session without shared state.

### D4 — Offline catalog (CLI available)

[cvmlab](simulation.md#offline-projects-and-catalog) checks the two bundled
models, pinned versions, paths, addresses, requested HAL services and
virtual line conflicts before execution. The SDK installs the examples
and descriptions. Studio uses the same project reader and model descriptions.
Extend the model registry as additional parts are selected.

**Acceptance.** Build each bundled example offline and reject conflicting
addresses, unsupported versions, unsafe paths and unavailable services
before launch. Document how to add a third-party driver and model.

## Pico 2 port

### P1 — Board contract and simulation (available)

Both the runner and debugger accept `--target sim-pico2`. The profile
uses [GP25 for the user LED](embedded.md#board-connections) and has no
mapped user button. Optional I²C inputs are deterministic. Board timing
and native firmware remain outside this simulation.

**Acceptance.** Compile [board.c](../examples/hal/board.c) once. On a fresh
Pico 2 simulation expect `LED on` and `no button`. Check a second toggle,
unavailable services, event overflow and independence of two VM instances.
Run the existing Feather and F446RE profile tests unchanged.

### P2 — First Arm firmware

The first build uses a USB CDC monitor and a separately loaded Blink guest.
CI cross-builds the UF2, native ELF and map. Validate board behavior with
the [first boot checklist](pico2.md). UART and a linked counter remain
separate qualification exercises.

Create a separate native firmware build using the [Pico C/C++ SDK](https://github.com/raspberrypi/pico-sdk)
and its `pico2` board definition. Record the SDK revision, compiler and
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

Register the LED, timer and console first. Add I²C on GP4 and GP5 for
the TMP102 and SSD1306 thermometer, then SPI loopback and
UART. Keep interrupt handlers native and post bounded events to the HAL
queue. Define pin ownership, timeouts and reset behavior in each driver.
Use short guest C examples shared by simulation and hardware.

**Acceptance.** Compare LED states and sensor reads, unplug the sensor,
exercise a bus timeout and check queue overflow. A stopped guest must
leave the monitor usable. Record which device state survives guest restart.

### P4 — RISC-V comparison

The [Hazard3 monitor](pico2.md) runs Blink and supports USB debugging and Interactive on hardware. Full comparison remains open. Keep the guest compiler,
application bytes, resource limits and HAL contract fixed. Avoid permanent
board configuration changes. Record the architecture in every test log.

**Acceptance.** Run the same counter, HAL fixtures, trap cases and
[benchmarks](benchmarks.md) on Linux, Arm and RISC-V. Compare full 32-bit
results, output, traps and image checksums. Report timing and memory
separately. Repeat monitor and debugger tests on both CPUs once available.

## Resident VM monitor

The [hosted monitor](monitor.md) implements the desktop reference shell,
two file-backed slots, MON1 client, sliced execution, DBG1 agent and Studio
controls. The board milestones below still require hardware qualification.
The desktop adapter allocates additional copies for staging and file commits.
Do not use its RAM footprint as the firmware budget.

The monitor is native firmware that owns the application slots, transport,
VM buffers and device bindings. It remains available when the guest exits
or traps. The host owns builds, source files, symbols and project settings.
Use a trusted local USB connection for the first release. Keep monitor
code out of application images and grant guests only declared HAL services.

### M1 — Protocol and command-line client

Write a versioned wire specification and a host reference peer before
adding USB. Implement a small CLI usable from scripts and the IDE. The
following table specifies board behavior. See MON1 for hosted commands.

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

**Available for RAM programs.** Studio hands the Pico 2 USB connection
to the [DBG1 agent](debug-protocol.md) after checking firmware support
and staging a verified image. See [source debugging](pico2.md#debug-blink-on-a-physical-pico-2).
The remaining work includes installed-slot debugging and recovery tests.

Keep DBG1 on a dedicated logical
channel. Define how the monitor passes exclusive VM ownership to the
agent and regains it on detach. Start with a fresh debug session. DBG1
resets the guest. Its hosted simulator reports event and I²C changes
via M records. Preserve this behavior and negotiate board capabilities
and any additional native write ranges over the monitor. Keep breakpoint evaluation on the desktop.

**Acceptance.** Check image identity before using the local debug map.
Compare scripted local and remote stops, caller locals, watches, edits
and traps. Exercise a HAL operation that changes RAM. On a broken stream
end the session, report the fault and reconnect without replaying a write.

## Integrated development environment

### I1 — Studio workspace

**Available on Windows, Linux and macOS.** The [workspace](studio.md) implements the counter
exercise, editable example copies, shared project settings and diagnostics.
The editor hands off to the debugger. The Tk desktop uses structured debugger snapshots
for inline inspection.

Keep the virtual screen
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

The [Tk desktop](studio.md#desktop-quick-start) supports gutter breakpoints,
source stepping, locals, device input, events and OLED inspection. The
standalone debugger retains its TUI. The desktop includes Stack, Watches,
Breakpoints and simulator Inputs tabs. The [qualification procedure](packaging.md#qualification)
covers installed packages and source workspace regressions.

Reuse `cvmdbg` commands and source mapping for breakpoints, stepping,
locals, watches and the call stack. Show the selected board, memory limits,
device states and pending events. Keep guest stdout, debugger traffic and
build messages distinct. Provide keyboard access and a narrow terminal
layout. Add focused examples for LED, console, timer and I²C.

**Acceptance.** Stop at a C line, inspect and edit a local, inject an
event and resume. Verify scripted sessions without a physical display.
Reject stale source maps and show disassembly when source is unavailable.

### I3 — One project, two execution targets

Studio can now suggest Pico SDK ports, check monitor capabilities and run
or debug a RAM program using the main Pico 2 (Hardware) target. Extend resource preflight,
upload progress, serial console and remote debug controls through the same
client used by the CLI. Show the selected device identity before upload.
Keep firmware installation separate from routine application deployment.
Offer a clear recovery path on version mismatch, cable loss or a bad image.

**Acceptance.** Run a program in simulation, select the Pico 2, upload
the exact same image, stop at the same breakpoint and inspect a local.
Reconnect after unplugging the board. Confirm the active image before
continuing. A first-time user should complete this exercise without an
external debug probe.

### I4 — Portable distribution and optional GUI

Package the CLI, guest libraries, local help, device catalog and console
workspace together. Test Linux first, then macOS and Windows. Resolve
shell, path and serial transport differences at the host boundary.
The Tk workspace has installed SDK tests for all three platforms.
Self-contained installers and serial transport still need release tests.

**Acceptance.** On each supported OS, start offline on a clean machine,
open an example from a path containing spaces, build, simulate, inspect a
variable and replay the same sensor sequence. Keep the headless tools
independently usable.

## Release evidence

Keep host tests in [CTest](../tests/README.md) with separate small example
sources. Make physical-board runs opt-in and label results by board,
revision and CPU. Publish the firmware build instructions, protocol
version, memory map, observed resource peaks, recovery steps and known
limitations with the release. Defer a graphical frontend, multicore
scheduling and additional boards until the end-to-end workflow works.

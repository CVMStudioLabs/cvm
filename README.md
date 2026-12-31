# CVM Studio

Write and debug C and [BASIC](docs/basic.md) programs on your desktop, in the
simulator or on a Raspberry Pi Pico 2.
Try a temperature sensor and OLED without buying hardware. The desktop
packages include the toolchain, examples and offline help. CVM is released
under the [MIT License](LICENSE).

**[Download releases](https://github.com/CVMStudioLabs/cvm/releases)** ·
**[Build the whole suite from source](docs/build.md)** ·
**[Development builds](docs/install.md#development-builds)** ·
**[Install Studio](docs/install.md)** · **[First launch](docs/studio.md#first-launch)**

Use a release for everyday work. Development builds preview upcoming changes.
Release and development builds lack publisher signatures and Apple notarization.

| Platform | Start here | Portable alternative |
| --- | --- | --- |
| Windows x64 | [Per-user installer](docs/install.md#windows) | ZIP |
| Linux x86-64 | [Run the AppImage](docs/install.md#linux) | tar.gz archive |
| macOS Apple silicon | [Drag from DMG](docs/install.md#macos) | ZIP |

**New in Studio 0.1.20.** Open the moving bars, analog gauge or simulated
climate dashboard from **File → Open examples** under **Displays** for C or
**BASIC** for BASIC. Type a graphics call for parameter hints. Break on the
show call and choose **Debug → Inspect framebuffer…** to compare guest
pixels with the simulated OLED. Studio warns about unsent frames. On USB,
Test connection explains scan support and you can review an acknowledged
OLED address before saving it in project settings.
See the [graphics guide](docs/graphics.md) and the optional
[I²C scan](docs/pico2.md) for a physical board.

All six packages include both resident monitors
for the non-wireless Pico 2. Choose **Help → Connect your Pico 2… →
Firmware processor** to save Arm Cortex-M33 (default) or RISC-V Hazard3.
[Install and check the selected monitor](docs/pico2.md#choose-a-processor)
or [compare the recorded timings](docs/benchmarks.md#physical-pico-2).
Desktop C and BASIC projects can also [export a standalone executable](docs/studio.md#standalone-desktop-executables).

**[Try Interactive C and BASIC](docs/repl.md#first-session)**. Choose
**Interactive** on Welcome, select **Desktop VM**, enter `6 * 7` and press
Enter. Try **Examples** to explore functions, debugging and the simulated
LED. Choose **Session → Debug source file…** to pause
in a trusted prompt file. **Review file…** shows what ran and what remains.
After a compiler error or runtime fault, choose
[Edit and retry…](docs/repl.md#edit-a-failed-file-submission) to correct
one submission. Check **Correction accepted** and open
[Variables](docs/repl.md#variables-panel) to inspect persistent integers
before choosing **Resume file**. Use **Locals** for the current call and
**Functions** for routine signatures. When loading a file again, review
any conflicting names before running its first line.
Keep your experiment with **Session →
Create project from session…**. On a physical Pico 2, Interactive needs
`CELL1`. Reading globals while paused also needs `GWORD1`, included in
monitors bundled since 0.1.12. Reading values between submissions needs
`GVALUE1`, included since 0.1.15. Check capabilities with `:board`.

**[Run Blink on a physical Pico 2](docs/studio.md#blink-on-a-physical-pico-2)**.
Studio 0.1.1 and later include the monitor in every desktop package. Choose
**Help → Connect your Pico 2… → Save monitor UF2…**.

![Debugging the simulated thermometer in Studio](docs/images/studio-pico-debug.png)

[Try the Pico 2 tutorial](docs/studio.md#build-a-pico-2-thermometer) ·
[Run a desktop example](docs/studio.md#run-a-working-example) ·
[Get help with installation](docs/install.md#troubleshooting) ·
[Report an issue](https://github.com/CVMStudioLabs/cvm/issues)

[Online manuals](https://cvmstudiolabs.github.io/cvm-docs/) · [Studio client](https://github.com/CVMStudioLabs/cvm-studio) · [Companion examples](https://github.com/CVMStudioLabs/cvm-examples) · [Simulator packages](docs/packages.md)

## Build the whole suite

Clone **only this repository** into any writable folder. It includes Studio,
both compilers, the linker, VM, debugger, simulator, libraries and examples.
See the [build guide](docs/build.md) for dependencies, Windows commands,
ZIP downloads, installation paths and tests.

On Linux or macOS with Git, a C compiler, Make, CMake and Python 3 with Tk installed, run

```sh
git clone https://github.com/CVMStudioLabs/cvm.git
cd cvm
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel 4
cmake --install build --prefix "$PWD/build/Studio SDK"
python3 "build/Studio SDK/bin/cvmstudio"
```

## Compiler and virtual machine

See [front ends and the guest ABI](docs/front-ends.md) for the shared register IR and the [CVM BASIC guide](docs/basic.md) for desktop and Pico 2 examples.

CVM compiles a subset of ANSI C for a portable 32-bit register machine.
The default tools and interpreter are written in C89. The VM core runs from
a read-only image with caller-provided memory and optional byte I/O callbacks.

## Documentation

- [Short user guide](docs/user-guide.md) — build the tools, compile a program, link multiple files and run tests.
- [Preprocessor](docs/preprocessor.md) — include search, macros, conditional compilation and source locations.
- [Compiler](docs/compiler.md) — language support, limitations, error recovery and object files.
- [Bootstrap guide](docs/bootstrap.md) — build the scanner for the VM and compare its output with the native tool.
- [Virtual machine](docs/vm.md) — execution model, instruction set, image format and embedding API.
- [Host interface](docs/host-interface.md) — native calls, controlled MMIO and simulated peripherals.
- [Embedded reference platform](docs/embedded.md) — Raspberry Pi Pico 2, thermometer wiring, proposed memory budget and hardware checks.
- [Multi-file desktop examples](docs/studio.md#three-multi-file-desktop-examples) — calculate resistor color codes, price a parts order and solve a maze in Studio.
- [Desktop VM projects](docs/studio.md#desktop-vm-projects) — choose a target and build type, run local programs and [customize the editor](docs/studio.md#appearance).
- [OLED graphics in C and BASIC](docs/graphics.md) — draw text, shapes and bitmaps on a simulated or physical SSD1306.
- [Simulation lab](docs/simulation.md) — run `bin/cvmlab show thermometer` after building to replay a sensor disconnect and view the virtual OLED.
- [Peripheral drivers and simulation](docs/peripherals.md) — run a virtual temperature sensor or add an I²C model.
- [Studio user manual](docs/studio.md) — [first launch](docs/studio.md#first-launch), [run a single C file](docs/studio.md#try-a-program-without-a-project), [first project](docs/studio.md#your-first-program), [multi-file walkthrough](docs/studio.md#build-and-debug-a-multi-file-project), illustrated [debugging tutorial](docs/studio.md#source-debugging), [shortcuts](docs/studio.md#keyboard-shortcuts) and [index](docs/studio.md#subject-index).
- [Studio development](docs/studio-development.md) — build the SDK, understand the architecture and qualify desktop changes.
- [Desktop C library](docs/libc.md) — guest headers, examples and limits.
- [Floating point](docs/floating-point.md) — optional native arithmetic for FPU targets.
- [Fixed-point math](docs/fixed.md) — integer-only arithmetic for embedded guests.
- [Offline Studio packages](docs/packaging.md) — installers, archives and self-tests.
- [Versions and releases](docs/releases.md) — identify builds, publish tags and verify downloads.
- [Pico 2 USB firmware](docs/pico2.md) — Arm Cortex-M33 and RISC-V Hazard3 setup, Blink, OLED-only test and recovery.
- [Monitor](docs/monitor.md) — hosted Pico 2 shell, cvmctl, simulated flash and Studio controls.
- [Pico 2, monitor and IDE roadmap](docs/roadmap.md) — milestones from the first board boot to source debugging over USB.
- [Debugger](docs/debugger.md) — debug C source and bytecode in a [console view](docs/debugger.md#console-view), inspect devices or [connect to a remote VM](docs/debugger.md#remote-debugging).
- [Hardware abstraction layer](docs/hal.md) — [board profiles and discovery](docs/hal.md#board-profiles), [event polling](docs/hal.md#native-interrupts-and-guest-events), console routing and typed peripheral drivers.
- [Benchmarks](docs/benchmarks.md) — measure execution time, bytecode size and peak VM resources, and compare fixed point, floating point and Python.

## Repository layout
See the [component guide](docs/components.md) for the independent compilers,
Studio client, SDK checks and project collections. The [online manuals](https://cvmstudiolabs.github.io/cvm-docs/)
are built from this repository.

[Source](src) contains the compiler stages, linker, hosted runner and embedded
core. The [target headers](include) define the available C library interface.
[Examples](examples) range from individual C expressions to a multi-file
counter. The [test guide](tests/README.md) explains how to run and extend the
suite.

Run `make` to create `bin/` for tools, `lib/` for VM, HAL, simulator and guest libraries and `build/`
for intermediate files. Try the [first program](docs/user-guide.md#build-and-run)
with `bin/cvmcc` and `bin/cvm`. Run `make clean` to delete all three directories.

In the `scripts/setup` shell, `build` builds the tools and libraries.
Use `build check` to build and run the [test suite](tests/README.md).
`build test` is equivalent to `build check` in that shell. See the
[installation and HTML guide](docs/user-guide.md#install-and-build-the-html-documentation).

See [CI and protected merges](docs/ci.md) for local preflight, pull requests and release checks.

See the [interactive C and BASIC guide](docs/repl.md) for session behavior.

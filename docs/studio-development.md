# Studio development and qualification

[Build the whole suite from source](build.md) covers dependencies, downloads,
folder layout and launch commands for Linux, macOS and Windows.

For everyday use see the [Studio user manual](studio.md). This document
covers building the graphical SDK, the division of responsibilities, and
testing changes. See [packaging](packaging.md) for native bundles and
[the roadmap](roadmap.md) for the wider deployment plan.

## Building Studio

Use CMake 3.16+, Ninja, a C compiler and a Python installation with
Tk 8.6. Check Tk with `python -m tkinter` or `python3 -m tkinter`.
Linux distributions may package it as `python3-tk`. The desktop CI
matrix uses Python 3.12, GCC on Linux, MinGW-w64 GCC on Windows and
Apple Clang on macOS. No pip dependencies are needed for the desktop.

For a fresh checkout, run the following commands in the project root.
On Windows put MinGW-w64 GCC and Ninja on PATH. Use `clang` in place of
`gcc` on macOS. Use the existing [build workflow](user-guide.md) if
your checkout already has a configured build directory.

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel 4
cmake --install build --prefix "build/Studio SDK"
```

Start the installed copy with `python "build/Studio SDK/bin/cvmstudio"`
or use `python3` where appropriate. Keep the installed bin, lib and
share directories together. Use a desktop session with a display.
For packaged application builds, see [packaging](packaging.md).

On Windows the [Studio build adapter](../src/studio_build.py)
invokes the native compiler stages with argument lists, creates
guest archives during SDK construction and supports the [project flags](studio.md#work-outside-the-example-picker). It needs no shell. The full `cvmcc` and `cvmar` scripts
and shell-driven regression suite remain POSIX tools. Use
`python bin/cvmlab run path/to/project.json` on Windows for the same
project workflow from the command line.

## Components and portability

| Component | Responsibility |
| --- | --- |
| CVM runtime | Execute bytecode with caller-owned buffers and explicitly bound services. |
| CVM SDK | Provide CLI tools, guest headers, libraries, examples, simulator models and debugging. |
| CVM Studio | Combine editing, builds, target selection, simulation and debugging using the same SDK. |

Keep these usable separately. Preserve plain C projects and reproducible
command-line builds. A project should record relative source paths,
include and library paths, compiler options, device versions, board profile
and simulation defaults. Keep personal window layout and transient inputs
outside the shared project. Treat downloaded descriptions as data and
never execute shell fragments from a catalog.

[The shared session](../src/studio_session.py) owns file checks, build
diagnostics, image verification and run results. The desktop runs
the session in a worker and drains a bounded queue on the Tk thread.
[Structured debugger snapshots](debugger.md#desktop-session) update
the source, locals and device views without interpreting terminal
escape sequences. Use `cvmdbg --tui` for a terminal debugger.

### Document and build lifetimes

The workspace keeps an ordered list of open documents separately from
the source and header buffers in a build plan. A shared buffer connects
the two lists. Opening an editor does not enroll the file in a project.
Project diagnostics and debugger locations can reopen a closed member.

SingleFile builds a Desktop VM plan directly from the active C source,
using a stable private source path for untitled buffers. The project and
single-file paths share verification, budget limits, VM execution and
debugger protocol. Standalone outputs are scoped to the Studio process.
Only project builds publish artifacts under the project directory.
Keep recent file paths and draft recovery records in user settings.

## Workspace and catalog

Use the [driver and model contract](peripherals.md) to populate the device
catalog. A useful entry includes a wiring diagram, required services,
address choices, guest library version, hardware verification status,
simulated inputs, limitations and an example that builds offline. Flag
pin and address conflicts before starting. Prefer explicit selection over
guessing a part from its I²C address.

The lab exposes numeric sensor controls and an OLED framebuffer
with a terminal preview. The desktop draws the same 128 by 64 pixels.
Use virtual time and scripted input sequences to replay a demonstration in
CTest. Keep the runtime and headless tests free of graphical dependencies.

See the [delivery roadmap](roadmap.md) for sequencing and acceptance tests.

## Qualifying Studio

On a configured test build, run the small independent cases with

```sh
cmake --build build
ctest --test-dir build -L studio --output-on-failure
```

Linux registers the two graphical tests when Tk, Xvfb and xauth are
installed. To check an installed SDK in a desktop session on any supported
OS, substitute its bin directory in both commands.

```sh
python tests/studio/desktop.py "build/Studio SDK/bin"
python tests/studio/stress.py "build/Studio SDK/bin"
```

The installed tests use disposable Desktop VM and simulator projects.
They cover editing, builds, diagnostic navigation, debugging, interruption,
recovery, project settings and layout. The stress test loads 65 files and
edits a 10,000-line source with enlarged Tk scaling at 850 × 560. CTest separately injects denied saves and
interrupted receipt writes, and tests Unicode filenames and split UTF-8
console reads. The hosted desktop jobs run both graphical tests before
packaging on Linux, Windows and macOS.

Before release, check keyboard navigation and readability on a physical
display at normal and enlarged scaling. Resize to 850 × 560, change themes,
inspect a local, switch panels and reopen the project. Confirm native file
dialogs and clipboard behavior. Help → Copy diagnostic report puts version,
OS, display, target and diagnostic count on the clipboard. Review before
sharing. It excludes source, paths, arguments and console text.

### Multi-file desktop acceptance walkthrough

Use the [converter exercise](studio.md#build-and-debug-a-multi-file-project)
with the installed SDK. The wizard copies three documented source files
from examples/desktop/converter. The installed desktop test uses the wizard,
editor controls, debugger and offline reader. The small CTest cases
`studio.duplicate_main`, `studio.missing_module` and `studio.converter_module`
check the linker messages and the extension from the manual separately.

When changing file actions, check a nonmember header, a closed module with
a breakpoint and a project path containing spaces. Check that browsing at a
pause leaves editors read-only. Verify Release and Debug switches while idle
and that both toolbar and menu prevent changes during execution. Check the
native folder opener on each desktop when qualifying installers.

### Standalone acceptance walkthrough

Use a disposable user configuration and the installed SDK. Follow
[First launch](studio.md#first-launch) with a small window, then maximize it.

1. Start at Welcome. Check keyboard access to New file, examples and help.
   Run the untouched starter and the greeting. Expect exit codes 0 and 42.
2. Save a source and edit a nested local header. Check buffers should see
   the edits without saving. Cancel Run at the save prompt, then accept it
   and verify the new result.
3. Switch between two files with different arguments and input. Debug one,
   stop and type in the editor. Confirm that the cursor returned to source.
4. Open the offline manual, follow First launch and enlarge a screenshot.
   Close the final tab and verify Welcome returns. Repeat with a project
   open and verify that closing all tabs keeps the project open.

## Planned hardware workflow

The current workspace targets the desktop VM and local simulation. Board discovery, physical
deployment and firmware recovery are future milestones.

The following is a proposed interaction, including controls that have yet to ship.

1. Open the bundled [temperature example](peripherals.md#pico-2-thermometer).
   The project names its driver, board profile and expected sensor address.
2. Select **Simulate**. The IDE shows the Pico 2, a connected sensor, a
   temperature input and the program's console. Change the sample, set a
   breakpoint, inspect a local and rerun without a USB connection.
3. Select **Connect**. Show board identity, firmware, attached or declared
   devices, available services and memory limits. Explain mismatches before
   upload. A bus alone cannot confirm that a particular sensor is attached.
4. Select **Upload**. Confirm the board and image checksum, transfer the
   tested image and run it. Keep firmware updates separate from app uploads.
5. Select **Debug**. Reuse the local source and map against the matching
   remote image. Show the current target and distinguish virtual input
   controls from real measurements. Disable unavailable operations.

### Pico 2 acceptance check

With testing enabled, build `test-binaries` and run
`ctest --test-dir build -R studio.pico --output-on-failure`. The LED and
transfer checks use the SDK without a display. Linux with Tk, Xvfb and xauth
also runs `studio.pico_walkthrough`. It exercises blank, imported, multi-file
and device starters, detects dependencies in an edited source, steps over
a sensor read, disconnects the device, exports a trace and runs a clean
copy of the shared project. Packaging CI runs the exercise against the installed SDK on Linux, Windows and macOS. Repeat the Help tutorial on native window
systems to check keyboard focus, sizing and platform file dialogs.

## Select a separate toolchain

Use `python3 src/cvmstudio.py --sdk "/path/to/SDK" --capabilities` to
inspect an installed prefix, or point to a checkout with a complete build.
Remove `--capabilities` to launch Studio. The prefix contains bin and lib.
An explicit `--sdk` overrides the absolute environment variable
`CVM_SDK_ROOT`. Without either, Studio uses its bundled or adjacent SDK.
Only select a trusted installation. The SDK supplies executable programs.

The installed `share/cvm/sdk.json` declares the guest ABI, register IR,
object, image and debugger formats. Studio intersects language IDs with
its known adapters and the tools present in bin. Unrecognized languages
cannot supply command names. The original 0.1.0 SDK predates the
manifest and is treated as C only. Existing projects need no migration.
The SDK version refers to the selected tools. Use `--self-test` with a
display to exercise compilation, simulation, execution and debugging.

### Mixed projects

With a BASIC-capable SDK, use File → Open examples → Desktop VM → basic.
The example uses a BASIC main, a C helper and the guest library. Use Debug
to step between languages. File → New BASIC file creates a standalone
program or a module in an open project. A schema 1 manifest specifies
the language of each source by its extension. A project cannot select an
SDK, executable or shell command. Syntax highlighting and debugger
expressions still use C conventions. See [the supported dialect](front-ends.md).

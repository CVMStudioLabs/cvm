# CVM Studio

Studio offers a [Tk desktop](#desktop-quick-start) and a
[console editor](#console-quick-start). Both work offline with the
[simulation lab](simulation.md), use the same JSON projects and run
the native CVM compiler stages, VM and debugger. Choose a [Desktop VM project](#desktop-vm-projects) or a virtual board. No hardware or account is required.

## Desktop quick start

After a normal build on Linux or macOS, run `bin/cvmdesk`. On Windows
run `python bin/cvmdesk` from the checkout. You can append a project
JSON path. See [desktop setup](#desktop-setup) to build from source.

1. Choose **weather** in the left column or the **Examples** menu.
   The first visit creates an editable copy under `~/CVM/weather`
   (the CVM folder in your home directory). Subsequent visits reopen it.
2. Select **Run**. Expect five lines starting at 23 C, including
   `sensor unavailable`, and ending at 27 C. The OLED pane shows the
   last frame from the simulated display. See **Build** for the verified
   image checksum, hosted memory limits and diagnostics.
3. On an unmodified example, click line number **35** beside
   `status = emc2101_sample(&degrees);`. A red dot marks a requested
   breakpoint. Select **Debug** to build a fresh image and pause at entry.
   Check the Debugger log for breakpoint acceptance, then **Continue**.
4. Inspect the highlighted line and the locals panel. Set **Temp °C**
   to 31 and click **Apply**. Enter `delete #1` in the command field
   under the log to remove the first breakpoint for this session.
   Select **Continue** and open **Console** to see the first reading
   change. The trace still drives later samples.
5. **Stop** ends the session and unlocks the editor. Click the gutter
   dot to remove the breakpoint for future sessions.

Use **File → New simulator project** to choose a new folder name and start with
a console greeting. **Open** accepts any trusted [lab project](simulation.md#offline-projects-and-catalog).
The tabs and file list switch between declared files. Build, Run and
Debug save all edits before compiling. A failed build clears the previous
results, blocks execution and selects the first recognized source error.

| Action | Shortcut |
| --- | --- |
| Open, save all | Ctrl-O, Ctrl-S (Command on macOS) |
| Find, go to line | Ctrl-F, Ctrl-G (Command on macOS) |
| Run, debug, build | F5, F6, F7 |
| Next source diagnostic | F8 or double-click the Build log |
| Next line, step into | F10, F11 |
| End the active session | Escape |

The editor stays read-only during execution and debugging. Breakpoints
are per open project and use source line numbers. Recheck them after
editing lines above a stop. Use unique source filenames without spaces
for gutter breakpoints. Parent directory names may contain spaces.
Use the debugger command field for `bt`, `watch`, `set sample = 1`,
`restart`, `display`, `q` and other [cvmdbg commands](debugger.md).
The LED, virtual clock, event count, temperature and OLED update at
debugger stops. Try **events → Debug → Inject event → Continue** and
check for A in Console. Simulator **Run** supplies EOF, limits execution to one
million instructions and shows the last captured OLED frame. Use
`cvmlab show` for all frames. Console text is a bounded preview.

## Desktop VM projects

Choose **File → New Desktop VM project** and enter a new folder name.
Studio creates a [C starter](../examples/desktop/main.c) and a UTF-8
`project.json`. Press F5 to run it on the development computer using
`cvm --target vm`. The compiler produces portable CVM bytecode. The
program uses CVM's guest C library and has no simulated device bindings.

To test keyboard input, try the [single-character example](../examples/desktop/input.c).
Copy its source into the editor, type Q into **Program input** and press
F5. To inspect the value, mark line 4, start Debug and Continue. The
locals panel should show `value = 81`. The input pane supplies a fixed
UTF-8 stream at launch, followed by EOF. It is independent of debugger
commands. Each new session starts at the beginning of the input.
Input stays in the window until another project is opened.

## Targets and build types

Use the **Target** and **Build type** selectors in the top bar.
They save immediately to the [local settings file](#configuration-locations). The console IDE uses
Ctrl-T for the target ID and Ctrl-Y to switch build type. The CLI reads
the same values. Stop execution before changing settings.

| Target | JSON `board` | Use |
| --- | --- | --- |
| Desktop VM | `vm` | Programs running locally on the development computer |
| Feather RP2350 | `sim-feather` | Virtual Feather and compatible peripherals |
| Pico 2 | `sim-pico2` | Simulated Pico 2 |
| STM32 F446RE | `sim-f446re` | Simulated STM32 board |
| Generic simulator | `sim` | Generic virtual devices |

**Debug** is the default for existing projects. It uses `-g` and
`-O0` or the project's `-O1`. Source debugging, stepping, watches and
locals work across targets. **Release** uses `-O2`, omits source maps
and disables the Debug action. Switch back to Debug to inspect source.

**Build** verifies and saves `build/Debug/app.cvm` with `app.cvmd` or
`build/Release/app.cvm` under the project directory. A failed build
leaves the last successful output on disk. **Run** and **Debug**
always compile and verify a fresh image before launching it.

## Managing a project

- Select an editor tab or project file, or use Ctrl-Tab and Ctrl-Shift-Tab
  to cycle between files. Each open buffer keeps its edits and undo history.
- Use **Files** to create or add a C source or header in the project tree,
  rename it, or remove it from the project. These operations save open
  files. Removal keeps the disk copy. The primary source can be renamed
  and must remain in the project. Update any affected include directives
  after renaming headers.
- **Recent** switches among the last ten projects opened in this window.
  **Open** accepts a project JSON path.
- **Project → Project settings** opens a resizable dialog. **General**
  sets the target and build type. **Compiler** controls warnings, debug
  optimization and header directories. **Linker** sets image format,
  section collection, library paths and library order. **Simulator**
  selects devices, trace, pins and service requirements. Enter lists one
  item per line. Save validates the whole project. Cancel discards edits
  made in the dialog.

To change a board project into a Desktop VM project, clear its devices,
pins, trace and service declarations in the same dialog. Adapt any C code
that calls device services. The verifier checks actual bytecode before
execution. The quick target selector preserves the previous settings
if they are incompatible with a requested target.

## Configuration locations

Studio keeps two editable settings directories. Both use UTF-8 JSON.
The user directory depends on the operating system.

| Operating system | New project defaults |
| --- | --- |
| Linux | `~/.config/cvmbench/` |
| Windows | `%APPDATA%\cvmbench` |
| macOS | `~/Library/Application Support/cvmbench/` |

**User defaults.** Choose **File → New project from defaults** or use
`bin/cvmstudio --new project "my program"`. On first use Studio creates
`settings.json` in the user directory. This initial configuration selects
a debug build for the desktop VM.

```json
{
  "board": "vm",
  "build_type": "Debug",
  "build": {
    "flags": ["-Wall"]
  }
}
```

Change this file directly or use **Save as new project defaults** in
Project Settings. This separate action writes the selected target,
build type and compiler flags immediately after confirmation. It leaves
the open project alone. Keep project-specific paths out of the user file.
The explicit New Desktop VM and New simulator actions override the starting
target. Bundled example copies retain their own known working configurations.

**Current project.** New projects copy the defaults to
`.cvmbench/settings.json` beside `project.json`. Changing user defaults
later has no effect on existing builds. The target and build type selectors,
the settings dialog and the console editor update this local file.
The CLI reads it too. A manifest with a different name such as
`weather.json` uses `.cvmbench/weather.json.settings.json` so multiple
projects in one directory stay independent.

`project.json` remains the shared project definition. It owns the primary
source, additional sources and headers. It supplies the original project
values when local settings are absent. Local keys override matching
project values. Inside `build`, individual lists are replaced as a unit.
Use the Files menu or edit the shared JSON for source membership.
Local settings never change the source list. The project stays usable
when copied without the hidden directory. To reproduce local overrides
elsewhere, copy the local settings too or put the desired values in the
shared project definition. Studio checks both files for external changes
and asks you to reopen before it writes over any edits.

### Editing project JSON

Here is a complete desktop project for a directory containing `main.c`.
Open it from either editor or use `bin/cvmlab run project.json`.

```json
{
  "schema": 1,
  "board": "vm",
  "build_type": "Debug",
  "source": "main.c",
  "devices": {},
  "requires": [],
  "pins": [],
  "trace": null,
  "build": {
    "flags": ["-Wall"]
  }
}
```

Use standard JSON without comments, trailing commas or duplicate keys.
After editing the JSON externally, reopen the project. Studio checks
for outside changes before writing. See the [multi-file example](#work-outside-the-example-picker)
for the optional build lists.

## Appearance

The Tk desktop reads [light.json](../themes/light.json) as its default
palette. Add `theme.json` to the [user directory](#configuration-locations)
and restart Studio. On Linux this is `~/.config/cvmbench/theme.json`.
A project can override individual colors in `.cvmbench/theme.json`.
Reopen the project to pick up local theme changes. Returning to a
different project restores its palette. A minimal example follows.

```json
{
  "font_size": 13,
  "keyword": "#5423A4",
  "current_line": "#DAF8F2"
}
```

Colors use `#RRGGBB`. Font size is an integer from 8 to 24 points.
Theme files are limited to 16 KiB. An invalid personal theme produces
a warning and falls back to light. An explicit `--theme` overrides the
user and local files for one launch. To try the [dark palette](../themes/dark.json)
from a checkout, run `bin/cvmdesk --theme themes/dark.json` or on Windows
`python bin/cvmdesk --theme themes/dark.json`. Installed themes live
under `share/cvm/themes`. Personal preferences stay outside project files.

## Desktop setup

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

Start the installed copy with `python "build/Studio SDK/bin/cvmdesk"`
or use `python3` where appropriate. Keep the installed bin, lib and
share directories together. Use a desktop session with a display.
These are SDK build instructions. Standalone installers, serial
deployment and physical board support are still planned.

On Windows the [Studio build adapter](../src/studio_build.py)
invokes the native compiler stages with argument lists, creates
guest archives during SDK construction and supports the project
flags below. It needs no shell. The full `cvmcc` and `cvmar` scripts
and shell-driven regression suite remain POSIX tools. Use
`python bin/cvmlab run path/to/project.json` on Windows for the same
project workflow from the command line.

## Console quick start

The original console IDE uses Python 3.8+ with curses. Its automated
terminal test runs on Linux. The desktop does not import curses.

After [building the SDK](user-guide.md), run `bin/cvmstudio` in a terminal.
Use the arrow keys and Enter to choose an example. Studio creates a working
copy under `~/CVM/<name>/` the first time. Selecting it again opens your
saved copy. Quit with Ctrl-Q and relaunch to switch projects.

1. Choose **weather** and press **Ctrl-R**. The Console should show 23 C,
   -5 C, a disconnected sensor, 12 C and 27 C.
2. Press **Ctrl-L** for the last OLED frame. Use **Ctrl-P** and **Ctrl-V**
   to scroll. Run `bin/cvmlab show ~/CVM/weather/project.json` in a shell
   to see every frame.
3. Press **Ctrl-D** to enter the full-screen [debugger](debugger.md).
   Try the commands below on a fresh copy. They pause before the first
   sensor read, change its value and resume through the recorded inputs.
   The line number assumes the original source.

```text
break weather.c:34
c
locals
controls
control 0x4c temperature 31
delete #1
c
display
q
```

You return to the same cursor with guest output in Console. Look for
31 C on the first line. The trace still drives the remaining samples.
For another exercise, open **events**, press Ctrl-D and type
`event 1 2 65`, `c`, then `q`. The guest prints A.

## Edit and rebuild

Try **counter** for a multi-file project. Press Ctrl-N to reach
`counter.c`, insert `return + ;` inside `advance` and press Ctrl-R.
Studio selects the first recognized source diagnostic. Press Ctrl-E to
cycle through any others. Delete the bad statement and press Ctrl-R again.
The expected output is `counter ok`.

| Keys | Action |
| --- | --- |
| Ctrl-H or F1 | Show keyboard help |
| Ctrl-T, Ctrl-Y | Select target ID or toggle build type |
| Ctrl-N | Cycle through sources and declared headers |
| Arrows, Home, End, Page Up/Down | Move around the file |
| Tab, Enter | Insert two spaces or a newline with matching indentation |
| Ctrl-Z | Undo an edit, up to 100 per file |
| Ctrl-F, Ctrl-G | Find text or go to a line |
| Ctrl-S | Save all files |
| Ctrl-B, Ctrl-R, Ctrl-D | Save all files, then build, run or debug |
| Ctrl-E | Select the next compiler diagnostic |
| Ctrl-L | Cycle through Build, Console, OLED and VM diagnostics |
| Ctrl-P, Ctrl-V | Scroll output up or down one row |
| Ctrl-Q | Quit, with a discard prompt for unsaved edits |

Use at least 36 columns and 10 rows. At 80 by 24 the shortcuts and
debugger side panel fit comfortably. Use UTF-8 files with single-column
characters for accurate cursor placement. Studio checks open files for
external changes before saving. Reopen if another editor changed a file.

Each build uses a new temporary directory and verifies the selected target. Build shows the
checksum and hosted VM limits. A failed build blocks Run and Debug.
Editing clears previous results. Run supplies EOF on stdin and stops after
one million instructions to bound loops. Use the [direct tools](simulation.md#direct-tool-workflow)
for larger runs or redirected input. Debug hands the terminal to
`cvmdbg --tui` and retains the last 64 KiB of guest stdout on return.
Use `display` inside the debugger for live OLED inspection.

## Work outside the example picker

Choose a new directory for a fresh copy. Studio refuses to overwrite an
existing directory. You can also open an existing simulation project by path.
Only open trusted projects. Building and running use the local SDK.

```sh
bin/cvmstudio --new counter "my counter"
bin/cvmstudio "my counter/project.json"
bin/cvmlab check "my counter/project.json"
bin/cvmlab run "my counter/project.json"
```

Use `bin/cvmstudio --help` for starter names. Project files follow the
[lab schema](simulation.md#offline-projects-and-catalog). The optional
`build` object accepts arrays of strings. For example, the counter adds
the following field to its project.

```json
"build": {
  "sources": ["counter.c"],
  "headers": ["counter.h"],
  "includes": ["."],
  "library_paths": [],
  "libraries": ["peripherals"],
  "flags": ["-O0", "-Wall"]
}
```

The top-level `source` is compiled first, followed by `sources`. List
editable headers in `headers`. Paths must stay inside the project.
The include and library search directories correspond to `-I` and `-L`.
Library names contain letters, digits and underscores. When omitted, the
library list defaults to `guest` for Desktop VM and `peripherals` for boards. All other lists default to empty.
Supported flags are `-O0`, `-O1`, `-Wall`, `-Wshadow`, `-Werror`,
`-std=c89`, `-mcvm1`, `-mcvm2` and `--gc-sections`. Modify the JSON
outside Studio and reopen the project to pick up new settings.

## Planned hardware workflow

The current workspace targets the desktop VM and local simulation. Board discovery, physical
deployment and firmware recovery are future milestones.

1. Open the bundled [temperature example](peripherals.md#try-a-temperature-sensor).
   The project names its driver, board profile and expected sensor address.
2. Select **Simulate**. The IDE shows the Feather, a connected sensor, a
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
escape sequences. The console interface still uses the debugger TUI.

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

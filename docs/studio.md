# CVM Studio

Studio is a Tk desktop application. It works offline with the
[simulation lab](simulation.md) and runs the CVM compiler, VM and debugger.
Choose a [Desktop VM project](#desktop-vm-projects) or a virtual board.
The standalone [debugger](debugger.md) retains its command prompt and terminal view.
The graphical launcher was previously called `cvmdesk`. Upgrade scripts to use
`cvmstudio`. The old curses editor has been retired. Project JSON is unchanged.

## Desktop quick start

After a normal build on Linux or macOS, run `bin/cvmstudio`. On Windows
run `python bin/cvmstudio` from the checkout. You can append a project
JSON path. See [desktop setup](#desktop-setup) to build from source.

1. Choose **thermometer** in the left column or the **Examples** menu.
   By default, the first visit creates an editable copy under `~/CVM/thermometer`
   (the CVM folder in your home directory). Subsequent visits reopen it.
2. Select **Run**. Expect five lines starting at 23 C, including
   `sensor unavailable`, and ending at 27 C. The OLED pane shows the
   last frame from the simulated display. See **Build** for the verified
   image checksum, hosted memory limits and diagnostics.
3. On an unmodified example, click line number **60** beside
   `status = tmp102_sample(&value);`. A hollow circle marks a requested
   breakpoint. Select **Debug** to build a fresh image and pause at entry.
   Check the Debugger log for breakpoint acceptance, then **Continue**.
4. Inspect the highlighted line and the locals panel. Set **Temp °C**
   to 31.25 and click **Apply**. Enter `delete #1` in the command field
   under the log to remove the first breakpoint for this session.
   Select **Continue** and open **Console** to see the first reading
   change. The trace still drives later samples. The TMP102 field accepts
   steps of 0.0625 °C. Inputs shows the raw count in sixteenths.
   Project settings → Simulator selects the OLED address. The thermometer
   uses 0x3d. Examples → weather opens the original Feather project.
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
editing lines above a stop. Studio resolves gutter breakpoints by full path,
including spaces and repeated filenames.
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
locals panel should show `value = 81`. By default the input pane supplies a fixed
UTF-8 stream at launch, followed by EOF. It is independent of debugger
commands. Each new session starts at the beginning of the input.
Input stays in the window until another project is opened.
For live stdin and program arguments see [Desktop console](#desktop-console).

### Three multi-file desktop examples

Choose **Examples → resistor**, **parts** or **maze**. Each opens a working
copy in your [project folder](#default-project-folder) under the example name
with Desktop VM and Debug selected. Leave Program
input empty and Interactive Run off for the first F5 run. No board, host
file access or extra libraries are needed. To experiment with another copy,
choose **File → New from template** and select a fresh directory.

For each exercise, click the line number beside the suggested statement,
press F6, then Continue. Studio should switch from the entry point in
`main.c` to the module containing the breakpoint. Stop before editing.

#### Resistor color codes

[main.c](../examples/desktop/resistor/main.c) handles input and diagnostics.
[bands.c](../examples/desktop/resistor/bands.c) converts an exact resistance
into color names through the [Bands interface](../examples/desktop/resistor/bands.h).
The gold band indicates 5% tolerance. The example covers whole-ohm values
from 10 to 99,000,000 with a black through blue multiplier.

- On empty input the program labels 220, 4700 and 1000000 ohms.
- Enter `4700`, `101` and `10` on separate lines in Program input. The
  first label is yellow, violet, red, gold. The middle value needs rounding,
  so it produces a diagnostic and the last value still gets a label.
- Break on `ohms /= 10;` in `encode_bands`. Step through the loop and
  observe how 4700 becomes 47 while the exponent reaches 2.

#### Parts shopping list

[main.c](../examples/desktop/parts/main.c) defines sample stock and prices.
[order.c](../examples/desktop/parts/order.c) sorts the records using a
`qsort` callback and calculates shortages. [report.c](../examples/desktop/parts/report.c)
prints the cost using integer cents. The modules share [order.h](../examples/desktop/parts/order.h).

- The four-kit order costs $49.30. Jumpers already in stock are omitted.
- Break on `total += cost;`. Inspect `buy`, `cost` and `total` on successive
  stops. The first purchase is three cables for 450 cents.
- Change `KITS` from 4 to 1. All components are now in stock, so the
  total falls to $0.00. Try changing the cable stock and predict the new total.

#### Maze solver

[main.c](../examples/desktop/maze/main.c) holds an editable map,
[solve.c](../examples/desktop/maze/solve.c) performs breadth-first search
and [draw.c](../examples/desktop/maze/draw.c) prints the route. The
[header](../examples/desktop/maze/maze.h) defines the dimensions.

- The original shortest route has 21 moves. Dots mark the intermediate cells.
- Break on `++search->tail;` in `visit`. Inspect `from` and `next`, then
  select the caller in Stack to see where the search expands.
- Replace the space immediately to the right of S with a wall (`#`).
  Keep the row width unchanged. The program reports `No route.` and exits
  with code 1. A second S or an incorrect row length produces code 2.

## Targets and build types

Use the **Target** and **Build type** selectors in the top bar.
They save immediately to the [local settings file](#configuration-locations). The CLI reads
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
- **Recent** switches among the last ten projects opened on this computer.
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
and the settings dialog update this local file.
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
Open it from Studio or use `bin/cvmlab run project.json`.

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
from a checkout, run `bin/cvmstudio --theme themes/dark.json` or on Windows
`python bin/cvmstudio --theme themes/dark.json`. Installed themes live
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

Start the installed copy with `python "build/Studio SDK/bin/cvmstudio"`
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

## Preferences and workspace restoration

Choose **File → Preferences** for the editor font, theme, indentation,
startup behavior and shortcuts. Size zero uses the theme. Personal uses
your theme file. Restore defaults resets these preferences when you save.
Restart Studio to apply changes to the editor and shortcuts. Each shortcut must be unique.

Studio stores preferences and recent paths in the user configuration
directory. Window geometry is restored when it fits the current display.
Reopening the last project is opt-in. When you switch projects or close
Studio, the selected tab, editor divider, cursor positions and breakpoints
are saved under the project's .cvmbench directory. Cursor and breakpoint
positions are restored only when the source content still matches.

### Default project folder

In **File → Preferences → Projects**, use **Browse** or type an absolute
path or a path starting with `~/`. Choose **Save** to apply it immediately.
The default is `~/CVM`. Studio records `project_directory` in the user
configuration directory's `preferences.json`. This location is separate
from the application installation and per-project settings. Choose a folder
outside the bundled examples to keep working copies separate.

New projects and **New from template** start in this folder. You can still
choose another destination. Studio creates the parent folder on first use.
**Open** starts there if it exists. **Examples → parts**, for instance,
creates or reopens `parts/project.json` beneath that folder.

Changing the folder leaves existing projects and edits in place. Use **Recent**
or **Open** to return to an earlier copy. **Restore defaults** followed by
**Save** restores `~/CVM` along with the other default preferences.
The command-line `--new` option continues to use the destination you give it.

## Source tools

Use Source for literal project search, replace, block indentation,
C89 block commenting, trimming trailing spaces, LF or CRLF conversion,
bookmarks and reloading external edits. Ctrl-H opens search and replace.
The list previews up to 2,000 hits. Replace all covers the chosen scope
and requires confirmation. Each changed buffer has its own undo history.
Matching delimiters highlight on cursor movement outside comments and strings.
Use Reload from disk after an external change. Studio asks before discarding
dirty text. Dirty buffers are checkpointed every five seconds in the local
settings directory while idle. After an unexpected exit, reopen the project
to accept or decline each recovery copy. Treat this directory as private
because it can contain unsaved source code.

## Building a project

File → New from template creates a separate working copy and opens settings.
Project → Project tree opens nested project files. In the Execution tab enter
one definition per line (for example `SAMPLES=8`), an output stem like
`out/meter`, and optional positive integer resource limits. The shared JSON
equivalents are `build.defines` (a list) and `execution` with optional
`output`, `budget`, `ram`, `registers` and `frames`. Run defaults to one
million instructions. The other limits apply to verification and debugging too
and cannot exceed the host VM capacities.

Build verifies the image before writing `out/Debug/meter.cvm` and its symbols.
Release uses a separate directory. Clean checks the adjacent .cvm.json
receipt and removes only matching outputs for the selected configuration.
Move older builds without receipts or modified outputs aside first. Rebuild
compiles from scratch and keeps the previous output until verification succeeds.
If publication is interrupted, rerun Build or Clean. The temporary receipt
recognizes both old and new hashes during replacement. A partial pair may
remain until retry. Run and Debug always compile fresh temporary images.
Double-click a Problems row to navigate. Stop cancels the active tool.

## Desktop console

Run streams output to Console and diagnostics to Stderr. The Console menu
loads a UTF-8 input fixture, copies or saves the selected output pane, and
clears it. The display retains recent output (up to 128 Ki characters and
about 2,000 lines). Build reports elapsed guest process time.

By default the input box supplies all stdin, then EOF. Enable Interactive Run
to keep stdin open. Type lines below the output and press Enter, or use
Console → Send EOF. Stop terminates a blocked guest. Debug uses fixed stdin
because the command channel belongs to the debugger.

For Run and Debug the arguments field accepts shell-style quoting without
shell expansion. Studio generates a temporary `<cvm_args.h>` with
`CVM_ARGC` and string macros `CVM_ARG_0`, `CVM_ARG_1`, etc. See
[arguments.c](../examples/desktop/arguments.c). This preserves the VM's
`int main(void)` entry point. Arguments become embedded constants in
temporary bytecode. Build always uses zero arguments.

## Source debugging

Choose Debug as the build type and click a line number. Gutter marks follow
line insertions until the next reload. Start Debug and check the Breakpoints
tab for accepted PCs, conditions and hit counts. The Debug menu adds session
conditions at the cursor. Use `delete #1` in the command bar to remove the
first active point. Gutter changes apply to the next launch.

Continue runs in 250,000-instruction intervals. Debug → Pause stops after
the current interval. Explicit commands such as `c 500` retain their own
limits. Step enters calls, Next steps over, Step out returns to the caller,
and Run to cursor advances within the current call or a shallower frame.
Double-click a Stack row to inspect that frame. Double-click a local to set
a value. The debugger validates the assignment against the selected frame.

Add expression displays up to 16 values in Watches at each stop. Watch writes
instead stops execution on a write. Registers, Memory, Disassemble and Globals
write to the Debugger transcript. Restart resets guest execution. Stop closes
the session. See [the command reference](debugger.md) for expression syntax.

## Checking and navigating unsaved code

After an idle edit, Studio checks a temporary copy of the project's sources
and headers with the SDK preprocessor, scanner, parser and code generator.
Open Check for messages or choose Source → Check buffers. Changes made while
a check runs invalidate its results. Use Build for linker diagnostics,
optimization settings, warnings and a verified image.

Put the cursor inside a name. F12 looks up a function using compiler source
records, then tries a source declaration and finally lists matches.
Source → Show signature includes an adjacent Doxygen block. Ctrl+Space
completes a prefix from project words. Find references lists whole-word
matches including comments and names in other scopes. Double-click one to
jump. These text searches do not resolve C scopes or macro expansion.

## Simulator instruments

Pause Debug on a simulated board. Inputs lists the attached models' current
controls and bounds. Double-click to change a value or inject a disconnect
or timeout. Simulator → GPIO input mask takes a word such as `0x20`.
Inject event takes three numbers (kind, source, value). Advance milliseconds
moves virtual time. Devices, Events and History use the debugger transcript.

Save input trace exports acknowledged control, GPIO and event commands at
their virtual timestamps. Save under the project, then select the file in
Project settings → Simulator for replay. Export before starting another
session or restarting. The trace captures interactive inputs only. It omits
the original trace, debugger commands, clock advancement and guest state.
Replay applies changes by virtual time, so execution between two stops at
the same timestamp may differ. See [trace format](simulation.md#trace-files).

## Window and help

Drag the dividers to resize the project, editor, output and target panes.
The View menu toggles sidebars and selects any output tab on small screens.
Hover over toolbar buttons to see assigned shortcuts. Help opens searchable
local Markdown manuals. Select a book, type a term and press Enter to move
between matches. F1 opens Studio help or the debugger manual when paused.

Desktop Run and Debug can optionally [access host files](libc.md#desktop-files).
Enable **Allow host file access** only for trusted code. The setting resets
when you open a project and grants access beyond the project folder.

## Fixed-point projects

In Project settings → Linker choose **Add fixed-point library** and apply.
The button copies target defaults into an explicit list when needed and
adds fixed once. Choose **Use HAL fixed point** to replace `fixed` with
`fixed_hal` on [targets with native acceleration](fixed.md#native-acceleration).
The two buttons switch between implementations in the same link position.
If you later switch boards, review that explicit list.
Include fixed.h in your source. Open **Help → Fixed-point math** for the
API. To inspect a signed word, use **Debug → Add fixed-point watch…** at
a stop and specify its fractional bit count. See the
[debugger guide](debugger.md#fixed-point-values).

## Everyday editing and debugging

### Shortcut ownership

Use Ctrl+O for Open and Ctrl+H for Search and replace (Command on macOS).
Cancelling either leaves the source intact. F1 opens help and F12 looks up
definitions. Preferences offers F2 through F11 and Escape for custom bindings.
Conflicting hand-edited preferences fall back to defaults. Restart after
changing preferences to refresh the welcome screen and bindings.

### Resolving external changes

Save and build check the disk copy. Use Source → Compare with disk to review
a unified diff. Keep editor acknowledges that snapshot and allows the next
save to replace it. Reload reads the disk copy. Cancel leaves both unchanged.
Checkpoints contain UTF-8 JSON with the text, newline convention and the
original file digest. Automatic saves retire checkpoints immediately. If a
checkpoint predates the disk version or lacks a digest, Studio preserves it
as a private conflict file and reports its location for manual comparison.

### Reading the breakpoint gutter

A hollow circle requests a stop on the next Debug. A filled circle confirms
an active breakpoint. A slash means disabled and × means inactive, for
example a blank line or a header compiled into multiple units. Inspect the
Breakpoints tab for IDs and hit counts. The debugger sends Studio a startup
map of PC, translation unit, line and full path. Studio sets the first PC
for each unambiguous location, including names with spaces and repeated
basenames. Formatting preserves the requested line numbers.

### Project and preference management

Cancel at the unsaved-changes prompt to keep the current project without
creating a destination. Recent → Remove from list forgets a project without
deleting files. Opening a missing entry also offers removal.

In File → Preferences, Export writes the current dialog values to JSON.
Import validates the entire file before changing the dialog. Restore defaults
resets the dialog. Choose Save to apply the project folder and restart for
editor changes. The exported file includes editor preferences and key
mappings. Import leaves the project folder unchanged. The local folder,
recent paths, project files and theme color definitions stay separate.

### Navigating a source file

Ctrl+F (Command+F on macOS) opens a persistent search bar for the current
file. Toggle Match case, use Enter or Shift+Enter to wrap through matches
and Escape to return to the editor. Ctrl+H opens project replacement.
The status strip shows one-based line and column, selected characters,
UTF-8 and line endings. Build reports elapsed compile and verification time
and diagnostic counts. A failed build opens Problems at the first source
diagnostic or Build if the failure has no source location.

### Compact layouts and inspection

The target and settings panels scroll when space is limited. Tab to reach
controls below the visible area. Locals retains its own scrollbars. View
toggles either sidebar and the project workspace remembers visibility and
widths. The simulator lists configured devices and retains the last input
snapshot until the next session. Select a local and press Ctrl+W or use
Debug → Watch selected local. Enter edits the selected value or selects a
stack frame. Run to cursor and conditional stops require an executable
line in a single translation unit.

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

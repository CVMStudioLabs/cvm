# CVM Studio

Studio is an offline Linux terminal IDE for the CVM simulator. It uses
Python 3.8 or newer with the standard-library curses module. The compiler,
VM and debugger still run independently without Python. No board is needed.

## First session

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

Each build uses a new temporary directory, compiles with debug information
and verifies the image against the selected simulator. Build shows the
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
library list defaults to `peripherals`. All other lists default to empty.
Supported flags are `-O0`, `-O1`, `-Wall`, `-Wshadow`, `-Werror`,
`-std=c89`, `-mcvm1`, `-mcvm2` and `--gc-sections`. Modify the JSON
outside Studio and reopen the project to pick up new settings.

## Planned hardware workflow

The current workspace targets local simulation. Board discovery, physical
deployment and a graphical frontend are future milestones.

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

Start with a keyboard-driven console workspace on Linux. Separate the
editor buffer, build diagnostics, device state and debugger session from
rendering. Pass structured records between components. Keep ANSI escapes,
OS-specific process handling, filesystem paths and serial discovery at
the edges. Avoid a second compiler, interpreter or expression evaluator.
Add a graphical frontend after the console workflow proves the interfaces.

Aim for one offline package per supported desktop OS with local help,
examples and a tested SDK. The present driver is a POSIX shell script.
Windows support needs a packaged execution environment or a portable
driver, native process and serial adapters, and clean-machine tests.
Test macOS and Windows independently before advertising support.

## Workspace and catalog

Keep the editor central with project files and devices on the left,
locals, watches, frames and resource limits on the right, and separate
build, console and debugger panes below. Preserve keyboard navigation and
a compact layout. Surface the selected target and build identity at all
times. A failed build disables deployment of stale output.

Use the [driver and model contract](peripherals.md) to populate the device
catalog. A useful entry includes a wiring diagram, required services,
address choices, guest library version, hardware verification status,
simulated inputs, limitations and an example that builds offline. Flag
pin and address conflicts before starting. Prefer explicit selection over
guessing a part from its I²C address.

The lab exposes numeric sensor controls and an OLED framebuffer
with a terminal preview. A graphical widget can consume the same pixels.
Use virtual time and scripted input sequences to replay a demonstration in
CTest. Keep the runtime and headless tests free of graphical dependencies.

See the [delivery roadmap](roadmap.md) for sequencing and acceptance tests.

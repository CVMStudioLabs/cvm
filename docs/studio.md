# CVM Studio user manual

Write ANSI C or BASIC, run it on the Desktop VM, or try a board with simulated
peripherals. The [physical Blink tutorial](#blink-on-a-physical-pico-2) uses
a Raspberry Pi Pico 2. The simulated thermometer requires no board.
The screenshots show Studio on Linux. The numbered labels are annotations.

## Contents

Explore [First launch](#first-launch), start with [one file and no project](#working-with-individual-files) or
choose a [startup mode](#startup-and-layout).

1. [Start Studio and explore the workspace](#desktop-quick-start)
2. [Create your first Desktop VM project](#desktop-vm-projects)
3. [Build and debug a multi-file project](#build-and-debug-a-multi-file-project) or [try three examples](#three-multi-file-desktop-examples)
4. [Manage files and move a project](#managing-a-project)
5. [Set the project folder and editor preferences](#preferences-and-workspace-restoration)
6. [Edit, search and recover source](#source-tools)
7. [Choose a target and configure a build](#targets-and-build-types)
8. [Build, run and read diagnostics](#building-a-project) or [export a desktop executable](#standalone-desktop-executables)
9. [Give a program input and arguments](#desktop-console)
10. [Debug a shopping list](#source-debugging)
11. [Run Blink on hardware](#blink-on-a-physical-pico-2), [Build a Pico 2 thermometer](#build-a-pico-2-thermometer) and [replay inputs](#record-and-replay-input)
12. [Look up toolbar buttons and output tabs](#toolbar-and-output-reference)
13. [Look up menu commands](#menu-reference)
14. [Look up keyboard shortcuts](#keyboard-shortcuts)
15. [Troubleshoot a problem](#troubleshooting-studio)
16. [Frequently asked questions](#frequently-asked-questions)
17. [Project files and command-line use](#configuration-locations)
18. [Index](#subject-index)

## Desktop quick start

On Welcome, **Create a desktop project…** opens a multi-file application.
The wizard remembers suggested starters such as Blink LED for each language and target while the dialog stays open.
**Simulate a Pico 2…** selects Blink LED. Both shortcuts start in Debug,
respect your language preference and let you change the form before Create.
**New project…** uses your usual defaults. **Connect a physical Pico 2…**
opens USB setup separately.

Check the preview in **New project** before choosing Create. It shows the
folder under Location, project.json, starter files, target, language and build
type. Import asks for files after Create. Only **Copy an example** shows an
Example selector and uses the example's settings. The preview writes nothing. **Destination** expands a leading `~/` and
shows the folder that Create will use. Enter just the folder name under
Project name. Choose a writable absolute Location or one starting with
`~/`. Create stays disabled while a name is invalid or the destination
already exists. Correct the inline message and check the resulting path.
Studio rechecks it when you click Create.

Choose **Tutorials** on Welcome or **Help → Tutorials** while working.
The guides open locally and leave your workspace unchanged. Start with
[Desktop C](#run-a-desktop-c-greeting), [Desktop BASIC](basic.md#debug-a-desktop-function)
or [BASIC Blink in the simulator](basic.md#first-embedded-program) without
a board. Only [C Blink over USB](#blink-on-a-physical-pico-2) needs hardware.

### Run a desktop C greeting

1. Choose **File → New file** and save the greeting as hello.c in a
   writable folder. Choose Desktop VM and Debug.
2. Run with F5. Look for Hello, world! in Console.
3. Click in the margin beside printf. Debug with F6. If paused earlier,
   choose Continue until printf is highlighted. Select Console and use
   Step over (F10) to print the message.
4. Stop if paused or choose Edit after completion. Change the greeting
   inside the quotes, save and run again. If no text appears, check
   Build for errors and make sure the output statement ran.

Next, [create a project](#desktop-vm-projects) to keep settings with your files.


### Desktop setup

| Package | Launch |
| --- | --- |
| Windows | Run the per-user installer or extract the full portable ZIP. Start CVMStudio.exe. |
| macOS | Copy CVMStudio.app from the disk image to Applications and open it. |
| Linux | Make the AppImage executable and run it, or extract the archive and start AppRun. |
| Built checkout | Run `bin/cvmstudio` from the repository root on Linux or macOS. On Windows use `python bin/cvmstudio`. |

Keep the installed files together. See [installation instructions](install.md)
for system requirements and [building the SDK](studio-development.md#building-studio)
for a source checkout. Use **Help → About** to identify your version.

### First launch

![Welcome with file and project actions, examples and recent work.](images/studio-welcome.png)

Choose **New file** (1) to try a program immediately. Use **Open file**
for an existing source. The project buttons (2) are for programs with a
project definition. **Browse examples** (3) opens the sample catalog.
Recent files and projects (4) fill in as you work. **Open thermometer**
opens a working copy. Press **Run** to see the simulated display.
**Set up Studio** is optional. Choose the editor font, theme and startup
behavior under Editor. Under Projects choose the project directory and
default target. Scroll the welcome page or use Tab on smaller displays.

![A new C file running Hello World and Program input in the sidebar.](images/studio-starter.png)

Check that **Desktop VM** (1) is selected. Edit the greeting (2)
or press **F5** to run the starter unchanged. The default prints `Hello, world!` and exits
with code zero. **Program input** (3) opens the argument and input fields.
The untitled tab (4) stays open after a run. To change the starter, see
[new file contents](#new-file-contents).

### Try a program without a project

1. Use the starter tab or choose **File → New file**. Check for **Standalone
   files** (1) in the header. If a project is active, close it first.
2. Replace the starter text with the short program below. Press **F5** (2) to run the untitled
   tab (3). The asterisk means your edits still need saving.
3. Look for the greeting in Console (4). The status bar reads
   **Program finished · exit code 42** (5) because the program returned 42.

```c
#include <stdio.h>

int main(void)
{
    printf("Hello from the Desktop VM!\n");
    return 42;
}
```

![An untitled standalone C program running on the Desktop VM and returning 42.](images/studio-standalone.png)

Choose **File → Save as** to keep the source, or close the tab and discard
the exercise. See [individual files](#working-with-individual-files) for
debugging, recovery and moving on to a project.

### Run a working example

1. Choose **File → Open examples → Desktop VM → parts**. Studio creates an editable copy in your
   [project folder](#default-project-folder). Later visits reopen that copy.
2. Check that **Target** shows **Desktop VM** and **Build type** shows **Debug**.
3. Press **F5**. In the unmodified example, **Console** ends with
   `Total: $49.30` and the bottom status reads `Program finished successfully · exit code 0`.
4. Click **report.c** to see how the program prints each line. Select
   **main.c** to return to the inventory.

![Studio after running Parts. The console shows a four-kit order totaling $49.30.](images/studio-workspace.png)

| Marker | What to try |
| --- | --- |
| 1 | Target and build type belong to the open project or selected standalone source. Stop execution before changing either. |
| 2 | Run starts a fresh build. Debug pauses at entry. Gray buttons become available as the session changes. |
| 3 | Select a source or header from Project Explorer. Find examples under File → Open examples. |
| 4 | Source tabs show the open buffers. An asterisk marks unsaved changes. |
| 5 | The right panel supplies program input on Desktop VM. Board projects show simulator controls here. |
| 6 | Console displays program output. Select Build to see compiler messages and resource use. |

Drag the dividers to resize panes. On a narrow display, use **View** to hide
either sidebar or **View → Output** to select a tab that is out of sight.
Hover over a toolbar button to check its assigned shortcut.

### Use offline Help

Choose **Help → Studio manual** at any time. **F1** opens this manual
during editing and the debugger manual while paused. Use the book selector
to switch manuals. Type a phrase and press Enter repeatedly to find matches.
Use **Top** to return to the contents. Choose **View full size** below a screenshot to enlarge it. The written steps also work without the images.

## Desktop VM projects

### Choose a starter

New project starts with your saved target and build type. The name becomes
a new directory under Location. Use **Single-file application** for the
target's greeting. Select **Pico 2 (Simulator)** or **Pico 2 (Hardware)** to reveal **Blink LED**, **Virtual timer**,
**Temperature sensor**, **OLED display** and **Digital thermometer**.
These starters include their device configuration. The blink program
toggles GP25 four times. Hardware projects build without a board and save
USB selection locally. Run and Debug require the resident monitor. All targets offer **Empty project** (blank main.c),
**Multi-file application** (a minutes converter on Desktop VM or a
three-file counter on a board) and **Import existing files**. Choose **Copy an example** for
another independent copy with that example's target and settings.

### Your first program

Build a small unit converter. You will edit a file, verify the output,
fix a compiler error and step into a function.

1. Choose **Project → New project**. Name it `minutes`, choose **Desktop VM**
   and **Single-file application**, then choose **Create**. Studio makes a
   new folder under Location. Use **Project settings** later to customize it.
2. Select **Debug** in the build type selector. Replace the contents of
   `main.c` with the following program. Save with Ctrl+S or Command+S.

```c
#include <stdio.h>

static int seconds(int minutes) {
  return minutes * 60;
}

int main(void) {
  int duration = 7;
  int result = seconds(duration);
  printf("%d minutes = %d seconds\n", duration, result);
  return 0;
}
```

3. Press **F7**. Look for a verified image in **Build**. Press **F5**
   and check **Console** for `7 minutes = 420 seconds`.
4. Delete the semicolon after `int duration = 7` and press **F7** again.
   Open **Problems** and double-click the first row.

![The missing semicolon on line 8 causes a diagnostic at the start of line 9.](images/studio-problems.png)

The diagnostic (1) says the compiler expected a semicolon when it reached
`int`. The highlight (2) shows where the compiler detected the error.
The missing semicolon belongs immediately after the 7 on line 8 (3).

5. Restore the semicolon and change 7 to 12. Click the line number beside `int result = seconds(duration);`.
   Press **F6**, then **Continue**. In **Locals / Arguments**, find
   `duration = 12`. Press **F11** to enter `seconds`. Choose **Debug → Step out**.
6. Continue to the end. **Console** should show `12 minutes = 720 seconds`.
   Select **Stop** if the debugger is still open. Clear the gutter mark
   by clicking its line number again.

Project Build, Run and Debug save edited members. Studio also checks for
[unsaved local dependencies](#managing-a-project). To check syntax without
saving, use **Build → Check buffers**. To resume later, open
`minutes/project.json` using **Project → Open project** or choose it under **File → Open recent**.

### Build and debug a multi-file project

Open this exercise from **Help → Multi-file tutorial**. Build a time
converter, stop inside its calculation and change the answer
in the debugger. Then add a second module and fix a missing implementation.

#### Create the converter

Choose **Project → New project**. Enter `TimeConverter` (1), choose
**Desktop VM** (2) and **Debug**, and select **Multi-file application** (3).
Choose **Create** (4). If the folder already exists, use another name.

![New project dialog for the Desktop VM converter with Debug selected.](images/studio-wizard.png)

Open these files in Project Explorer. The links below show the originals.

| File | What it does |
| --- | --- |
| [main.c](../examples/desktop/converter/main.c) | Sets the duration to seven minutes and calls seconds. |
| [convert.h](../examples/desktop/converter/convert.h) | Declares the function so both source files agree on its arguments and return type. |
| [convert.c](../examples/desktop/converter/convert.c) | Defines the function and computes the result. |

Press **F7** to build. The Build tab lists both C sources. The preprocessor
reads the header through each include. The linker combines the compiled
modules. Expand **Build outputs** to find the VM image. Press **F5** and
look for `7 minutes = 420 seconds` in Console.

#### Step across a file boundary

1. Open main.c and click the gutter at `int total = seconds(duration);`.
   Press **F6** to pause at entry, then **F5** to reach the call.
2. Press **F11** to step into seconds. Project Explorer (1) follows you
   into convert.c. Click the gutter at `return result;` (2) while paused
   and press **F5** to reach it.
3. Select **Stack**. The top frame is seconds. The next frame is its
   caller, main (3). In **Locals / Arguments** (4) confirm that minutes
   is 7 and result is 420.

![The converter paused in convert.c with two stack frames and the result visible.](images/studio-converter.png)

4. Double-click the caller in Stack. Find duration in Locals. Choose
   **Debug → Return to current instruction** to inspect seconds again.
   Choose **Debug → Watches → Add expression** and enter `result + 1`.
   Watches should show 421.
5. Choose **Debug → Set value** and enter `result = 421`. The watch becomes
   422. Press **Shift+F11** to step out, then continue to completion.
   Console now says `7 minutes = 421 seconds`. The change was temporary.
6. Choose **Stop**, then **Debug → Clear all breakpoints**. Run again
   and confirm the original 420. A watch that refers to a local variable
   may become unavailable after its function returns.

#### Add a source and header together

Choose **Project → New file**. Enter `display` (1), choose **Source and
header** (2) and keep **Add to current project** (3) selected. Leave
the comments and guards enabled (4). Choose **Create**.

![Create a display module with project membership, documentation and header guards.](images/studio-module.png)

1. In display.h add `int rounded_minutes(int value);` immediately before
   the final `#endif`. In main.c add `#include "display.h"` with the other
   includes. Change `int duration = 7;` to `int duration = rounded_minutes(420);`.
2. Press **F7**. This time the declaration is valid, but the linker cannot
   find the implementation. Open **Problems** for the missing symbol and
   **Build** for the original linker message. If the implementation already
   exists, check that its source appears under Source files.
3. Append this definition to display.c below the generated include.

```c
/** Round a short, nonnegative duration to the nearest minute. */
int rounded_minutes(int value)
{
  return (value + 30) / 60;
}
```

4. Press **F5**. Expect 420 seconds again. Remove the semicolon after
   `return (value + 30) / 60` and build. Double-click the diagnostic in
   Problems to open display.c. Restore the semicolon and choose **Build →
   Rebuild**.
5. Set a breakpoint on the return line in display.c. Close its tab, choose
   **Project → Close project**, then reopen TimeConverter through **Project →
   Open recent project**. Press **F6** and continue. The closed module
   should reopen at your breakpoint with value equal to 420.

### Three multi-file desktop examples

Choose **File → Open examples → Desktop VM → resistor**, **parts** or **maze**. Each opens a working
copy in your [project folder](#default-project-folder) under the example name
with Desktop VM and Debug selected. Leave **Program input** empty
and **Interactive input** off for the first F5 run. No board, host
file access or extra libraries are needed. To experiment with another copy,
choose **Project → New project → Copy an example** and give it a new name.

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

## Startup and layout

Welcome offers New file and Open file for standalone programs, project
commands, Browse examples, Getting started and the Studio manual. The three
most recent files and projects have direct shortcuts. **File → Open recent**
shows the longer history. Close the last standalone tab to return here.
Closing all tabs inside a project leaves the project open.

Choose **Welcome**, **Empty document** or **Restore workspace** under
**Preferences → Editor → On startup**. An explicit command-line path takes
precedence. On macOS use the application menu for Preferences and Quit.
**View** toggles the toolbar, status bar, sidebar, target and output panels.
Use **Reset window layout** to bring them back. Zoom changes the current font
size. Right-click an editor, Console, Stderr or Inputs for related commands.

### Panels while editing and running

Standalone editing starts with the file list and editor. **Program input**
in the sidebar or View opens the Desktop VM input and argument controls.
Run shows output and the target panel. Debug adds locals and arguments.
Stop returns to editing with the last result available. A failed build
reveals its diagnostics. Simulator hardware appears only on board targets.

Use View to change panel visibility. Studio remembers your choices separately
for editing, running and debugging. **Reset window layout** clears those
choices. Project Explorer and project settings appear inside projects.

## Working with individual files

Use **File → New file** or **Open file** to edit a document without a project.
**Save** writes the active tab. **Save as** names a new document or opens a
separate copy of a project member without changing membership. **Save all**
writes all edited documents. Close one or all tabs from File. Cancelling a
close keeps the tabs open. Open a project JSON with **Project → Open project**.

### New file contents

Choose **Preferences → Editor → New C files**. **Minimal main** opens a
runnable function with the cursor inside its body. **Empty file** starts
blank. **Hello World** is the default and prints a greeting. **Custom** reads `template.c`
as UTF-8 from the user configuration directory shown in Preferences.
Save this file yourself with a text editor. An unreadable template produces
a warning and a blank document. The setting applies to the next New file.
The Empty document startup choice always starts blank.

**File → New header file** starts a blank .h document. Save it alongside
your source before including it. Headers cannot run by themselves.
Hover over a toolbar button for its description and assigned function key.

### Tabs and recovery

Studio adds parent folders to distinguish matching filenames. Look in the
title bar for an asterisk marking edited text and in the status bar for the
path when switching files. The first Save As creates the default folder if
needed. In a project it starts in the project directory.

After stopping Debug you can type in the active editor immediately.
Use the × on a document tab or middle-click it to close. Right-click for
**Close others** or **Close all**. Hover to see the full path. The sidebar
lists all project members, even when closed. Select a member to reopen it.
Look under Other open files for unrelated documents. **File → Open recent** separates files
and projects. Removing a recent entry leaves the original on disk.

Studio stores standalone recovery copies in the user configuration folder
under `recovery`. After an unexpected exit it offers to recover untitled
drafts at startup and named files when reopened. Project recovery stays
in local settings. Restoring the workspace reopens named tabs, with cursor
positions and breakpoints for unchanged files.

### Run a single C file

Use **File → New file** and replace the starter text with `int main(void) { return 42; }`. Press
**F5** to see **Program finished · exit code 42**. F7 builds and F6 starts the source debugger
in Debug mode. Untitled code and build outputs stay in temporary storage.
Save the file to keep your work. Studio saves a named source before running.
Quoted includes resolve relative to that file. Before Build, Run or Debug,
Studio asks to save edited local includes, including nested headers. Cancel
leaves your edits alone and stops the build. This check scans literal quoted
includes and can also find lines inside conditional blocks. The compiler
decides which branches are active. Linker failures such as a missing `main`
count as errors even without a source location.

Standalone files use the Desktop VM, with the default build type, flags and
definitions. Each standalone tab keeps its own Debug or Release choice,
program arguments, standard input and Interactive input switch. Restoring
the workspace restores build type and interactive mode for unchanged files.
Arguments and input stay in memory. Switching standalone documents turns
off host file access. While a project is open,
F5 runs that project. **Build → Run current file** runs only the selected C
file on the Desktop VM with host file access disabled in a project.

## Managing a project

### Add a module

With a project open, Ctrl+N, the New button and **Project → New file** open
the same dialog. Enter a base name such as `display`. Choose **Source and
header** for display.c and display.h with a matching include. Select Doxygen
comments and header guards as needed. New modules have no second main.
Clear **Add to current project** to keep the files outside the build.
Text files are always outside the build. Files are created in the project
root and existing files are never replaced.

Customize the UTF-8 files `module-source.txt`, `module-header.txt` and
`module-comment.txt` in your user configuration folder. Missing files use
built-in defaults. A source template can contain `$comment` and `$include`.
A header can contain `$comment`, `$begin` and `$end` for optional guards.
Use `$file`, `$module` and `$guard` for the filename, stem and guard name.

Build, Run and Debug also check for unsaved files outside the member list
reached by literal quoted includes, including nested headers and configured
include folders. Save the listed dependencies or cancel. Inactive conditional
includes can trigger this prompt. Check buffers uses edits under the project
folder without saving them. Adding a header to the project makes it part of
the normal project save operation.

A tab represents an open document. Project membership determines which files
are built. Removing a member keeps its file on disk and its open tab available.
Use **Project → Project tree** to reveal and focus Project Explorer.
Select a source or header to open it. An asterisk marks edits. Expand
Libraries and Build outputs for the current configuration. Other open files
are outside the build. Right-click a file to inspect properties or open its
folder. When idle, use the same menu to rename, change membership, create
a module or add files. Select multiple files in the project directory to
add them in sequence. Earlier additions remain if a later one fails. Select the manifest and press Enter for settings.

- Select an editor tab or project file, or use Ctrl+Tab and Ctrl+Shift+Tab
  to cycle between files. Each open buffer keeps its edits and undo history.
- Use **Project** to create or add a C source or header in the project tree,
  rename it, or remove it from the project. Adding existing files, renaming and removing save edited project members. Removal keeps the disk copy. The primary source can be renamed
  and must remain in the project. Update any affected include directives
  after renaming headers.
- **Project → Open recent project** switches among the last ten projects opened on this computer.
  **Project → Open project** accepts a project JSON path.

### Create a project from existing work

Choose **Project → Create project from file** to copy the active C buffer,
including edits, to a new Desktop VM project. Untitled code becomes `main.c`.
The original stays unchanged. For multiple files choose **New project →
Import existing files** and select saved sources and headers with unique names. Studio
copies them into one new folder. The first C file is the primary source.
Update relative includes if the old layout used subdirectories.

**Add current file** includes an open source or header already in the project
folder. **Close project** closes its members and keeps unrelated tabs open.

### Move or share a project

Save all files and close Studio. Move the entire folder, including the
hidden `.cvmstudio` directory if you want the local settings, layout and
breakpoints. Open the moved `project.json` and choose **Build → Rebuild**
to refresh source locations. Remove the old entry under **File → Open recent**.
Source, header, library and trace paths in the manifest are relative.
Check absolute filenames that your own C code may use.

When sharing a project, include the manifest, source files, headers and
any required data or traces. Save settings, then choose **Project → Save shared
project configuration…**. Review the preview, especially definitions and
paths, before saving. This publishes the board, peripherals, pins, trace,
services and build lists into the project file. It clears matching local
overrides and preserves the local build type and execution preferences.
The General tab lists differences from the shared file. Keep recovery copies and private
workspace state out of public repositories.

## Preferences and workspace restoration

Choose **File → Preferences** for the editor font, theme, indentation,
startup behavior and shortcuts. Size zero uses the theme. Personal uses
your theme file. Restore defaults resets these preferences when you save.
Restart Studio to apply changes to the editor and shortcuts. Each shortcut must be unique.

Studio stores preferences and recent paths in the user configuration
directory. Studio remembers the main window size even when you start on
the Welcome screen. If you quit while maximized, Studio requests a maximized
window on your next launch. Restoring the window brings back its previous
size. When you change displays, Studio keeps dimensions that still fit
and lets the desktop choose a new position if needed.
Restoring a workspace is opt-in. When you switch projects or close
Studio, the selected tab, editor divider, cursor positions and breakpoints
are saved under the project's .cvmstudio directory. Cursor and breakpoint
positions are restored only when the source content still matches.

### Default project folder

![Preferences with the Projects tab, default location and Save button marked.](images/studio-preferences.png)

Open **File → Preferences → Projects** (1). Choose **Browse** or enter
an absolute path or a path starting with `~/` in the location field (2).
Click **Save** (3) to apply it immediately.
The default is `~/CVM`. Studio records `project_directory` in the user
configuration directory's `preferences.json`. This location is separate
from the application installation and per-project settings. Choose a folder
outside the bundled examples to keep working copies separate.

New projects and example copies start in this folder. You can still
choose another destination. Studio creates the parent folder on first use.
**Open file** starts there if it exists. **File → Open examples → Desktop VM → parts**, for instance,
creates or reopens `parts/project.json` beneath that folder.

Changing the folder leaves existing projects and edits in place. Use **File → Open recent**
or **Project → Open project** to return to an earlier copy. **Restore defaults** followed by
**Save** restores `~/CVM` along with the other default preferences.
The command-line `--new` option continues to use the destination you give it.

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

### Appearance

The Tk desktop reads [light.json](../themes/light.json) as its default
palette. Add `theme.json` to the [user directory](#configuration-locations)
and restart Studio. On Linux this is `~/.config/cvmstudio/theme.json`.
A project can override individual colors in `.cvmstudio/theme.json`.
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

## Source tools

Use Edit for literal project search, replace, block indentation,
C89 block commenting, trimming trailing spaces, LF or CRLF conversion,
bookmarks and reloading external edits. Use Ctrl+H (Command+H on macOS) for search and replace.
The list previews up to 2,000 hits. Replace all covers the chosen scope
and requires confirmation. Each changed buffer has its own undo history.
Press Enter after `{` to indent one level. Type `}` as the first character
after indentation to line it up with the opening brace. Inline braces leave
the line’s indentation unchanged.

Matching delimiters highlight on cursor movement outside comments and strings.
Use File → Reload from disk after an external change. Studio asks before discarding
dirty text. Studio checkpoints dirty buffers every five seconds while idle.
See [Tabs and recovery](#tabs-and-recovery) for the storage locations. After an unexpected exit, reopen the project
to accept or decline each recovery copy. Treat this directory as private
because it can contain unsaved source code.

### Navigating a source file

Ctrl+F (Command+F on macOS) opens a persistent search bar for the current
file. Toggle Match case, use Enter or Shift+Enter to wrap through matches
and Escape to return to the editor. Use Edit → Search and replace for edits across open tabs. Check **All open files** before replacing text.
The status strip shows one-based line and column, selected characters,
UTF-8 and line endings. Build reports elapsed compile and verification time
and diagnostic counts. A failed build opens Problems at the first source
diagnostic or Build if the failure has no source location.

### Checking and navigating unsaved code

After an idle edit, Studio checks a temporary copy of the active standalone
source or the project's sources and headers with the SDK preprocessor, scanner, parser and code generator.
For a saved standalone source, Check also uses edited local headers reached
through quoted includes inside the source folder. It leaves them unsaved.
Open the Check output tab for messages or choose Build → Check buffers. Changes made while
a check runs invalidate its results. Use Build for linker diagnostics,
optimization settings, warnings and a verified image.

Put the cursor inside a name. F12 looks up a function using compiler source
records, then tries a source declaration and finally lists matches.
Edit → Show signature includes an adjacent Doxygen block. Ctrl+Space
completes a prefix from project words. Find references lists whole-word
matches including comments and names in other scopes. Double-click one to
jump. These text searches do not resolve C scopes or macro expansion.

### Resolving external changes

Save and build check the disk copy. Use File → Compare with disk to review
a unified diff. Keep editor acknowledges that snapshot and allows the next
save to replace it. Reload reads the disk copy. Cancel leaves both unchanged.
Checkpoints contain UTF-8 JSON with the text, newline convention and the
original file digest. Automatic saves retire checkpoints immediately. If a
checkpoint predates the disk version or lacks a digest, Studio preserves it
as a private conflict file and reports its location for manual comparison.

## Targets and build types

Use the **Target** and **Build type** selectors in the top bar.
For standalone files each open tab remembers its own target and build
type until closed. New files start on Desktop VM. Open a buildable
source or project and stop execution to activate the pull-downs.
**Build → Target** provides the same choices.

Project choices save immediately to the [local settings file](#configuration-locations).
The target controls where **Run** and **Debug** execute. Neither action
installs a program in flash. To manage installed applications, open
[Build → Hardware Device Monitor](#hardware-device-monitor) for the physical
board or [Developer Tools → Simulated Device Monitor](#simulated-device-monitor)
for local testing. Each monitor connects to its own destination regardless
of the selected target.

**Pico 2 (Hardware)** adds `"usb": true` locally to the Pico 2 build profile.
This setting stays on this computer when you share project settings.
The CLI uses the board profile for local verification and simulation.
The port name is never saved in project settings.

| Target | JSON `board` | Use |
| --- | --- | --- |
| Desktop VM | `vm` | Programs running locally on the development computer |
| Feather RP2350 | `sim-feather` | Virtual Feather and compatible peripherals |
| ESP32-P4 (Simulator) | `sim-esp32p4` | [Virtual button, LED and timer exercise](simulation.md#esp32-p4-simulator) |
| Pico 2 (Simulator) | `sim-pico2` | Simulated Pico 2 |
| Pico 2 (Hardware) | `sim-pico2` with local `usb` enabled | Physical Pico 2 via its resident monitor |
| STM32 F446RE | `sim-f446re` | Simulated STM32 board |
| Generic simulator | `sim` | Generic virtual devices |

**Debug** is the default for existing projects. It uses `-g` and
`-O0` or the project's `-O1`. Source debugging, stepping, watches and
locals work across targets. **Release** uses `-O2`, omits source maps
and disables the Debug action. Switch back to Debug to inspect source.

In a project, **Build** verifies and saves `build/Debug/app.cvm` with `app.cvmd` or
`build/Release/app.cvm` under the project directory. A failed build
leaves the last successful output on disk. **Run** and **Debug**
always compile and verify a fresh image before launching it.

### Project settings

Choose **Project → Project settings**. The current local file is listed
on **General**. Scroll a page or press Tab to reach lower controls.

![The Execution page shows out/meter as the output stem and a one-million-instruction budget.](images/studio-settings.png)

1. **Settings tabs.** General selects the target and build type. Compiler
   sets warnings, debug optimization and header search paths. Linker sets
   the image format, unused section removal, library paths and link order.
   Hardware selects devices, addresses, pins, a replay trace and required
   services. Enter list items one per line.
2. **Definitions.** On Execution, enter one macro per line, such as
   `SAMPLES=8`. Leave fields blank to keep their defaults.
3. **Output stem.** Enter a relative path without an extension.
   `out/meter` writes `out/Debug/meter.cvm` in Debug builds.
4. **Limits.** Set the instruction budget for Run, RAM in bytes,
   registers in words and maximum frames. Leave blank unless testing
   resource constraints. Values must be positive integers.
5. **Save as new project defaults** writes the target, build type and
   flags for future projects after confirmation. It does not commit
   pending changes to this project.
6. **Save settings** validates and applies the current project's choices.
   **Cancel** discards pending changes. It cannot undo a separate save of
   new project defaults.

To change a board project into a Desktop VM project, clear its devices,
pins, trace and service declarations in the same dialog. Adapt any C code
that calls device services. The verifier checks actual bytecode before
execution. The quick target selector preserves the previous settings
if they are incompatible with a requested target.

### Fixed-point projects

In Project settings → Linker choose **Add fixed-point library** and apply.
The button copies target defaults into an explicit list when needed and
adds fixed once. Choose **Use HAL fixed point** to replace `fixed` with
`fixed_hal` on [targets with native acceleration](fixed.md#native-acceleration).
The two buttons switch between implementations in the same link position.
If you later switch boards, review that explicit list.
Include fixed.h in your source. Open **Help → Fixed-point math** for the
API. To inspect a signed word, use **Debug → Watches → Add fixed-point watch…** at
a stop and specify its fractional bit count. See the
[debugger guide](debugger.md#fixed-point-values).

## Standalone desktop executables

1. Open a C or BASIC project and select **Desktop VM**. For a single file
   use **Project → Create project from file…** first. Finish any active
   run or debugging session.
2. Choose **Build → Build standalone executable…**. Pick a name and
   destination in the Save dialog. On Windows keep the `.exe` extension.
3. Studio saves the project sources, compiles a fresh Release image and
   verifies it before bundling it with the desktop VM. The Build tab
   shows the destination. Cancel the dialog to leave the project alone.
4. Open a terminal in the destination directory. If you used the default
   name, run `./app` on Linux or macOS, or `.\app.exe` in Windows
   PowerShell. Supply any console input in that terminal.

You can copy just the executable to a compatible computer with the same
OS and native architecture. Studio and a separate .cvm file are unnecessary.
The export runs without command-line arguments. The Studio input buffer,
argument settings, host file permission and run limits are not embedded.
Programs requiring **Allow host file access** should use the regular VM
with `--files`. Export only trusted code. Studio does not run it during export.

Your build selector stays unchanged. Normal Build, Run and Debug still
use their own images. Clean leaves exported executables alone. A failed
build keeps the last export. If the destination is busy, close the running
application or choose another name. This is a console executable for the
current host. macOS uses the system codesign tool for local ad hoc signing.
Distribution signing and notarization are separate steps.

## Building a project

In Debug and Release, **Problems** shows the source file, line and byte
column recorded by the compiler. Double-click an undefined symbol to go
to the use that failed to link. For a duplicate, the first row identifies
the conflicting definition. Press **F8** to visit the earlier definition
listed as a note. Both rows describe one error. For a macro, look at the
invocation. Studio converts UTF-8 byte columns to editor positions.

Read **Build** for the complete linker message. Older libraries, objects
built without source positions and a missing entry point can produce
errors with no source row. Rebuild the affected objects to refresh their
paths and positions. See [linker diagnostics](compiler.md#linker-diagnostics).

For project settings entered on the Execution tab, the shared JSON
equivalents are `build.defines` (a list) and `execution` with optional
`output`, `budget`, `ram`, `registers` and `frames`. Run defaults to one
million instructions. The other limits apply to verification and debugging too
and cannot exceed the host VM capacities.

Build verifies the image before writing the selected output and its symbols.
Release uses a separate directory. Clean checks the adjacent `.cvm.json`
receipt and removes only matching outputs for the selected configuration.
Move older builds without receipts or modified outputs aside first. Rebuild
compiles from scratch and keeps the previous output until verification succeeds.
If publication is interrupted, rerun Build or Clean. The temporary receipt
recognizes both old and new hashes during replacement. A partial pair may
remain until retry. Run and Debug always compile fresh temporary images.
Select a row to read the complete wrapped message below the table. Scroll
within the details for long paths. **Copy diagnostic** copies the path, line,
column and message. Next and Previous Error update the selection too.

Double-click a Problems row to navigate. Stop cancels the active tool.

## OLED graphics

Choose **Tutorials → Pico 2 · OLED graphics (C and BASIC)** on Welcome
or under Help for the offline walkthrough. **Help → OLED graphics** opens
the reference. Press **F1** inside a function name such as `GFX_RECT`
in BASIC or `gfx_text` in C to jump to its arguments and effect.

On Welcome choose **Browse examples** and open **OLED graphics in C** or **OLED graphics in BASIC**. Run on the Pico 2 simulator first. The [graphics guide](graphics.md) covers the fonts, drawing functions, sample readings, wiring and physical display.

## Blink on a physical Pico 2

**What you need.** Use the non-wireless Raspberry Pi Pico 2 and a Micro-USB
data cable. The onboard LED is enough. USB supplies power and carries
debugging traffic. No external probe, Pico SDK or cross-compiler is needed.

### Prepare and connect

1. From Welcome choose **Connect a physical Pico 2…**. If this board
   already runs the CVM monitor, connect normally and go to step 3.
2. Select **Firmware processor** (Arm Cortex-M33 by default or RISC-V Hazard3).
   Choose **Save monitor UF2…** to copy that monitor to Downloads.
   This choice only affects the exported file. To switch processors, repeat
   this step with the other image. Both use **Pico 2 (Hardware)** and the
   same guest project, debugger and REPL. Back up
   anything you need on the board. Hold BOOTSEL while connecting USB,
   release it, then copy the UF2 to the RP2350 drive. This replaces the
   firmware. Wait for the drive to disappear and a serial port to appear.
3. Choose **Test connection**. Confirm the suggested port belongs to this
   board. Expect Cortex-M33 or Hazard3 (RISC-V) and source debugging support. If the check
   fails, see [USB troubleshooting](#usb-troubleshooting). A port name
   alone does not identify the firmware.

### Create FirstBlink

Click **New Blink project…**. Alternatively choose **Project → New project…**
and select the target, build type and template shown below. Name it
FirstBlink, select C, choose a writable project folder and click **Create**.

![New hardware project with Debug and Blink LED selected.](images/studio-usb-wizard.png)

### Run and debug in RAM

1. Press **F5**. Confirm the port if prompted. The LED should blink twice.
   Expect two pairs of LED on and LED off lines in Console and exit code 0.
2. Click the gutter beside the delay_ms call. Press **F6** and then
   **Continue**. Look for the highlighted line, **Paused · RAM only**
   in the right pane and **edge = 0** under Locals.
3. Click **Step over** to step over the delay. Continue to the next breakpoint.
   The LED should now be off and edge should be 1. Click **Stop**.

![First delay breakpoint on the physical board with the loop counter visible.](images/studio-usb-debug.png)

### Install and check startup

1. Choose **Build → Install application…**. Confirm the source, physical
   port and available space. On a fresh board both slots are free.
   The example below already has an older blink application installed.
2. Name the application blink. Select **Run automatically at startup**,
   click **Install application** and review any replacement or startup
   change. Wait for the installed and verified message before unplugging.
   This command saves the image without starting it immediately.

![Flash review showing the project, port, image size, slot capacity and automatic startup.](images/studio-usb-install.png)

3. In **Build → Manage installed applications…**, select blink and click
   **Verify**. Look for **Automatic** under Startup. The example below
   shows the older, valid 156-byte copy before replacement. Its size
   differs from the 284-byte Debug build above. After installation expect
   a matching build on firmware with CHECKSUM support. See
   [verification results](#manage-installed-applications) for older firmware.

![Application directory with the existing automatic startup slot and one available slot.](images/studio-usb-manager.png)

4. Click **Reboot** to test guest startup. Close the monitor, unplug USB,
   then reconnect normally without BOOTSEL. Blink should run once and
   finish with the LED off. You can repeat the power test without Studio.
   If the board blinks but Studio loses access, recheck the port and
   Linux group permissions after reconnecting.
5. To undo startup, choose **Disable autorun**. This leaves the program
   installed. Select its row and choose **Delete** only to remove it.

## Source debugging over USB

Choose **Pico 2 (Hardware)** for a standalone file or project. Close any serial terminal.
Studio automatically releases an idle hardware monitor for Run and Debug.
Stop its guest first if active. **Run** (F5) streams output to
Console. **Debug** (F6) requires the Debug build type. Both use RAM only.
Build, Rebuild and Clean work without a board. To return to simulation
select **Pico 2 (Simulator)**. The one-time **Debug → Debug Pico 2 over USB…**
command also works from the simulator without changing the selection.

Studio checks USB metadata for Pico SDK serial devices (2e8a:0009)
using Linux sysfs, macOS ioreg or Windows pySerial. This check opens no
ports. One match pre-fills the editable field. Multiple matches appear
in the prompt with no default. If detection fails, type the port, such
as `/dev/ttyACM0`, `/dev/cu.usbmodem…` or `COM4`. Verify the first
selection and click **OK**. Studio remembers that port for Run, Debug
and the Hardware Device Monitor across tabs and projects until you quit Studio.
It checks the monitor identity on each connection. A connection error
never starts a simulation.

Use **Build → Pico 2 USB port…** to change the selection while idle.
Close the separate monitor window first. Clear the field and click
**OK** to ask again next time. Cancel keeps the current choice. The
**Physical Pico 2** panel shows the selected port. It reports RAM execution,
paused debugging or monitor activity. The last firmware and flash directory
snapshot refreshes on connection tests, Run, Debug and monitor requests.
The startup marker identifies the autorun slot. A cached list does not
mean the cable is still connected. Use **Manage applications…** to reconnect. Studio prompts again
if a detected device disappears, its reported USB serial number changes,
or the connection failed. If USB serial numbers are unavailable, check
the port manually when swapping boards. Neither the port nor the USB
serial number is written to settings.

Source debugging requires firmware advertising DBG1. The debugger loads a fresh
RAM copy, checks the image fingerprint, and stops at entry. Click a gutter
line, press Continue and inspect the highlighted line, Locals, Watches,
Stack and Console. Restart resets the guest. Stop releases the port. Flash
applications are unchanged. Board peripherals and elapsed time are real.
Simulator injection, replay and virtual instruments are unavailable.
Pause takes effect between execution batches and can wait for guest I/O
or a delay. See the [Blink exercise](pico2.md#debug-blink-on-a-physical-pico-2).

## Connect your Pico 2

Choose **Connect a physical Pico 2…** on Welcome or **Connect your Pico 2…** in Help.
**Save monitor UF2…** exports the bundled firmware to a local file.
**Installation guide** opens the offline BOOTSEL steps. **Test connection**
asks for a port and checks firmware, source debugging support and board
capabilities. It releases the connection after the check and leaves flash
and guest output alone. **New Blink project…** opens the wizard with the
hardware target and Debug build selected.

## USB troubleshooting

Look in the Hardware Device Monitor console, the Build tab for Run or the Debugger
tab for Debug. A port can appear in the selection dialog even when
your login cannot open it. On Linux, reconnecting a Pico removes
temporary permissions, even when the port name stays the same.

For a port owned by `dialout`, compare `id -nG` (active session) with
`id -nG "$USER"` (account membership). If only the second lists
`dialout`, save your work and **log out of the desktop and back in**.
Opening another terminal usually inherits the old groups. Start Studio
again after logging in. If both list the group, check the current port
and device permissions. If neither does, see the
[Linux access instructions](pico2.md#linux-permissions-after-reconnecting)
for permanent and temporary options.

For a busy port, close other serial applications. For a missing port,
check the USB cable and choose **Build → Pico 2 USB port…** again.
For a timeout or incompatible reply, verify the port and monitor version.
See [USB troubleshooting for the Pico 2](pico2.md#usb-troubleshooting).

## Install a Pico application

Select **Pico 2 (Hardware)** and stop debugging. Choose **Build → Install
application…** to save a fresh build in flash, or **Install and run…** to
also start it immediately. The hardware panel offers **Install…** too.
Check the source, serial port, byte count and available slots. Choose a
name and optionally **Run automatically at startup**. Only one application
starts automatically. Clearing that option for the current startup slot
disables startup. Installing a different application with the option clear
leaves startup alone. Review any replacement or startup change before
confirming. Cancel leaves the board unchanged.

Studio verifies the installed image before setting startup or launching.
If a later operation fails, check **Build → Manage installed applications…**
before retrying. The image may already be installed.

## Manage installed applications

Choose **Build → Manage installed applications…**. Select a row to run,
verify, replace or delete that slot. **Autorun** selects the sole startup
application. **Disable autorun** clears startup for the whole board.
**Reboot** restarts the guest environment and tries that selection.

**Verify** checks the installed VM image. Its table result compares size
and, when firmware advertises CHECKSUM, the upload checksum with the last
saved build of the selected configuration. Build again after editing, then
verify again. A matching size alone cannot establish a match. Older monitor
versions can still validate the application. The comparison is informational.

## Hardware Device Monitor

**Source debug** hands the USB port back to Studio and starts a fresh
Debug build of the open hardware project or file in RAM. It leaves the
selected flash slot intact. Use **Advanced → Instruction Debug** to step
the installed copy at VM instruction level. The advanced section contains
registers, instruction stepping and raw monitor commands.

Install the [Pico 2 monitor](pico2.md) and choose **Build → Hardware Device Monitor**.
Select **Pico 2 (Hardware)** before deploying over USB. Switching project,
standalone source or execution destination resets the suggested application
name and restores RAM mode on hardware. Check the source path and slot
in the replacement prompt before confirming.
Confirm or enter a port if prompted. Try Blink with **Build into RAM only** checked.
**Build & run** and **Build & instruction debug** then use volatile memory. Clear the
checkbox to install into a named flash slot. Run, Instruction Debug, Verify, Delete
and Autorun operate on named slots. Select an installed name to enable
slot operations. Pause requires a running guest. Continue, Step and Regs
require a paused guest. Stop the guest before changing flash. The instruction controls are the same
as in the Simulated Device Monitor. Close the monitor to release the port before
using cvmctl. No temperature sensor is required for Blink or oled_check.

## Simulated Device Monitor

Use **Developer Tools → Simulated Device Monitor** to try installing and controlling applications
on a simulated Pico 2. This separate window uses a local SDK with cvmmon.
It needs no USB device. Close it before opening the Hardware Device Monitor.

1. Open the Digital thermometer project before opening the monitor. The
   window shows its simulated flash path and OLED address. Check for 0x3d
   with this project. Reopen the monitor if the address changes.
2. Enter a short application name such as `thermo`. Select **Build & run**.
   Studio builds and verifies the current program and uploads it to one of
   two slots. Confirm before replacing an existing name. The simulated sensor
   stays at 25 °C. Expect five readings and a halted result of zero.
3. Use **Run** to run the installed copy again. **Verify** checks it.
   **Pause**, **Continue** and **Stop** control a running guest.
4. Expand **Advanced** and select **Instruction Debug** to start an installed copy paused at its entry PC, or
   **Build & instruction debug** to rebuild and replace the selected slot first.
   **Step** executes one instruction. **Regs** shows the register values.
   Enter `BREAK 12` for a stop at instruction 12, or `BREAK 0` to clear it.
   Use normal Studio Debug for source stepping and watches.
5. **Autorun** marks the selected application for startup. **Reboot** tries
   it. **Disable autorun** cancels that selection. **Delete** removes a slot.
   Closing the monitor stops the guest and preserves the directory.
   Studio always reconnects in recovery mode. Select a name to run it.

The monitor uses fixed simulated inputs and the monitor memory budget.
Project replay traces, live instruments and desktop filesystem grants apply
to ordinary Studio sessions. For control commands and limits see the
[monitor reference](monitor.md).


## Desktop console

Run streams output to Console and diagnostics to Stderr. The **View → Console** submenu
can load a UTF-8 input fixture and copy, save or clear the retained text.
The display keeps up to 128 Ki characters and about 2,000 lines. Build reports elapsed guest process time.

Preloaded answers supply stdin through EOF. With an empty box, enable
**Interactive input (Run and Debug)** to type lines below the output.
Desktop BASIC enables this by default. Press Enter to submit an answer
or use View → Console → Send EOF. While debugging, wait for the input
prompt before typing an answer. Stop terminates a blocked guest.

For Run and Debug the arguments field accepts shell-style quoting without
shell expansion. Studio generates a temporary `<cvm_args.h>` with
`CVM_ARGC` and string macros `CVM_ARG_0`, `CVM_ARG_1`, etc. See
[arguments.c](../examples/desktop/arguments.c). This preserves the VM's
`int main(void)` entry point. Arguments become embedded constants in
temporary bytecode. Build always uses zero arguments.

### Try interactive input

Choose **File → Open examples → Desktop VM → resistor**. Leave **Interactive input** unchecked.
Enter `4700` and `101` on separate lines in **Program input / stdin**.
Run once to see the color code and a validation message. Debug reuses
the same input from the beginning. To enter values one by one, clear
the input box, enable **Interactive input**, press F5 and enter each value
in the field **below** the output. Choose **View → Console → Send EOF** to finish.

### Host file access

For a trusted desktop program that uses files, enable **Allow host file access** and confirm the prompt. It applies to Run and Debug. Relative
paths start in the project directory. The program can also read, change
or delete files elsewhere with your account's permissions. Leave access
off for unfamiliar code. Opening a project resets permission.
See [Desktop C library](libc.md#desktop-files) for supported file operations.

## Source debugging

Choose Debug as the build type before starting. During execution the build
configuration stays locked. Browse other sources from the sidebar, tabs or
project tree. All remain read-only until Stop, including newly opened tabs.

### Follow the first purchase

Use an unmodified **parts** project. If you have already edited the example,
choose **Project → New project → Copy an example → parts** and create a fresh folder.
Keep Desktop VM and Debug selected.

1. In `report.c`, click the line number beside `total += cost;` inside
   `print_order`. Press **F6**. The initial stop is at program entry.
2. Open **Breakpoints**. Check for an enabled entry, then choose
   **Continue**. Studio selects `report.c` and highlights the statement
   it is about to execute.
3. In **Locals / Arguments**, check `buy = 3`, `cost = 450` and `total = 0`.
   Choose **Debug → Watches → Add expression**, enter `total + cost` and open
   **Watches**. The value is 450 cents for three cables.

![Parts paused before adding the first purchase. Locals show cost 450 and total 0. Watches shows their sum.](images/studio-debugger.png)

4. Use **Step over** (1) to execute the highlighted statement (2).
   **Locals** (3) now shows `total = 450`. The expression (4) becomes
   900 because it adds the same cost to the updated total. An expression
   is evaluated again at each stop.
5. Type `bt` in the command field (5) and press Enter. Read **Debugger**
   or open **Stack**. Double-click the caller to inspect its variables.
   Return to the innermost frame before continuing.
6. Choose **Continue**. At the next purchase, `cost` is 1000 and `total`
   is still 450. The watch predicts 1450 cents. Select **Stop** to finish
   the session, then click the gutter mark to remove it.

### Stop only on a large purchase

1. With no gutter breakpoints set, start **Debug**. While paused, select
   `report.c` and put the cursor on `total += cost;`.
2. Choose **Debug → Conditional breakpoint** and enter `cost > 1500`.
   Check **Breakpoints** and choose **Continue**.
3. The first matching purchase is the SSD1306. Verify `cost = 1995`.
   Choose **Debug → Watches → Watch writes** and enter `total`. Continue and inspect
   the write report in **Debugger**. The new total is 3445 cents.
4. Enter `unwatch` to clear data watches. Use **Stop** to end the session.
   A conditional breakpoint created through the menu lasts for this session.

A **watch expression** displays a value when execution stops. A **write watch** causes a stop when the program writes the watched object. To see
a change made by the debugger, pause in `print_order`, double-click a local,
enter an assignment such as `buy = 1` and inspect it. This changes live VM
state. It leaves the source file unchanged. Restart for a clean run.

### Reading the breakpoint gutter

Click the gutter or use F9 while paused to add or remove a stop immediately.
Use **Debug → Return to current instruction** to return to the innermost
frame after browsing. The Breakpoints list shows location, state, hit
count and any condition. Select a stop and press Space to disable or enable
it for this session. At normal completion Studio selects Console and
reports the VM result. Restart reruns the image and Stop returns to editing.

Disabled gutter breakpoints keep their slash after Edit, rebuild and Debug.
They move with the source when inserting lines and are restored for unchanged
files when reopening the project. Enable a live stop with **Space**.

Project breakpoints stay with the file when you close its tab or rename
it through Studio. Reopening the project restores stops for unchanged files,
including closed members. **View → Output → Breakpoints** lists stops.
Select a row and use **Go to source** or double-click to open its file.
**Enable** or **Disable** changes a live stop. **Remove** deletes one stop.
After clearing, use **Undo clear** or **Debug → Undo clear breakpoints**
before editing affected files, adding stops or changing sessions. It restores
closed-file requests and disabled stops. Recreated live stops get fresh IDs
and hit counts.

**Remove all** clears saved and live stops while idle or paused. Hover
over a button for a description below the table. **Clear all breakpoints** includes
closed members.

The gutter is the strip beside the line numbers. A hollow circle requests a stop on the next Debug. A filled circle confirms
an active breakpoint. A slash means disabled. During Debug a hollow circle
means the requested stop is inactive. Hover over the circle or open
**Breakpoints** to see why. Double-click its row to visit the source.
While paused, click the hollow marker again to remove it, or select its
Breakpoints row and press Delete. Right-click offers **Remove breakpoint**.
Removing an inactive request leaves execution paused. If a new stop cannot be set while paused, a temporary tip and the Debugger
log explain why. For blank lines choose an executable statement. For a shared header try
a unique location in the calling file. The status bar keeps the paused line. Inspect the
Breakpoints table for the ID, state, location and hit count for this run.
Inspecting values or disabling the current breakpoint keeps the original
pause reason and hit count until execution resumes. The transcript shows
one pause for that stop.
At a breakpoint, the status bar also shows Hits alongside the source
location, even with Console selected. Restart returns Hits to zero. The command-line debugger and raw VM details
retain cumulative counts for the session. Select a row
to read the wrapped source path and condition or inactivity reason below
the table. Press Enter to visit the source or Space to toggle a live stop.
The selected stop keeps keyboard focus across updates, so press Space again to reverse the change. Studio accepts spaces and
repeated filenames in different directories. Check the marks after editing
or reloading a file. Gutter changes and F9 apply while paused and persist on the next launch. Use
`delete #1` to remove breakpoint 1 for this session.

### Stepping and inspection

Studio opens **Debugger** at the first stop. Select **Console** to follow
program output while you step or continue. Studio keeps your selected
output tab open through breakpoints and program exit. The source editor
still follows execution across files.

Continue runs in 250,000-instruction intervals. Debug → Pause stops after
the current interval. Explicit commands such as `c 500` retain their own
limits. Step into enters calls, Step over executes a call as a unit, Step out returns to the caller,
and Run to cursor advances within the current call or a shallower frame.
Double-click a Stack row to inspect that frame. Double-click a local to set
a value. The debugger validates the assignment against the selected frame.

Add expression displays up to 16 values in Watches at each stop. Watch writes
instead stops execution on a write. Registers, Memory, Disassemble and Globals
write to the Debugger transcript. Restart resets guest execution. Stop closes
the session. See [the command reference](debugger.md) for expression syntax.

## Build a Pico 2 thermometer

This exercise uses the Pico 2 simulator, a TMP102 temperature sensor and
an SSD1306 OLED. From Studio, **Help → C · Pico 2 thermometer** opens this page.
No board, debugger probe or external SDK is required.

1. Choose **Project → New project**, enter `Thermometer` and choose
   **Pico 2 (Simulator)** as the target. Leave the build type at **Debug**.
2. Set **Language** to **C**. Choose **Digital thermometer** under Template and click **Create**.
   Studio copies the program and a scenario file into your project folder.
3. Open **Project → Project settings → Hardware**. Check the reserved
   pins (1). The source detection button (2) helps when adapting other
   programs. This starter already selects both I²C devices (3), OLED address
   `0x3d` and the `thermometer.trace` replay file (4). Click **Cancel**
   to leave those settings intact.

![Hardware settings with Pico 2 pins, driver detection, selected devices and scenario file.](images/studio-pico-hardware.png)

### Configure hardware from source

In **Project settings → Hardware**, check the device names or choose
**Detect devices from C includes and BASIC calls**. Studio scans literal
include lines in C sources and headers and sensor and display calls in BASIC. It adds matching
catalog devices and the peripherals library, and recognizes `fixed.h`
for programs such as the thermometer. It does not evaluate conditional
compilation. Review the devices, OLED address and Linker list before saving.
On Pico 2, GP4 and GP5 are reserved for I²C0 and GP25 drives the LED.
Use **Save shared project configuration** to distribute the setup.

## Simulator instruments

The board, real-time delay option and configured devices appear first.
Select **Advanced simulator controls** for virtual time, event counts,
high pins, input recording and Save. Collapse it again to reclaim space.
The choice lasts for the Studio session. Hiding controls does not stop
recording or discard inputs. Physical USB connection status remains visible.

To watch a program like Blink, check **Real-time delays (Run)** in the
simulator panel before pressing F5. Studio displays the LED, pins, clock and
attached display during delays. Stop interrupts a long delay. This session
setting applies to simulated boards using an SDK that supports pacing.
Uncheck it to run at full speed again. Debug, USB and desktop runs keep
their usual behavior. Short pulses can fall between screen updates.


Run shows the final board state. Debug refreshes these same instruments at
each pause. Read the virtual clock, queued events, LED and active output
pins in the simulator panel. Configuring an OLED or temperature sensor
reveals its controls. A fast blink can finish before you see an edge.
Use a breakpoint in the loop to inspect intermediate states.

### Control the Pico 2 thermometer

1. With the project open, confirm **Pico 2 (Simulator)** (1) and press F5.
   You can also use **File → Open examples → Displays → thermometer**.
   Find the call to `tmp102_sample(&value)` (2) in `thermometer.c`.
2. Check the simulated devices (3), the final OLED frame (4) and the
   five readings in Console (5). The third reading deliberately simulates
   a disconnected sensor. The final reading is 27 C.

![A simulated TMP102 and SSD1306 with 27 C on the OLED and a planned sensor outage in Console.](images/studio-thermometer.png)

3. Set a gutter breakpoint at `status = tmp102_sample(&value);`.
   Press F6, then **Continue**. The temperature controls become available
   while paused. Set **TMP102 °C** to `31.25` and click **Apply**. The
   TMP102 accepts increments of 0.0625 °C. Check **Inputs** for 31.25 °C.
   Click **Step over** once to execute the sensor read (1). Compare your
   applied temperature (2) with **Inputs** (3) and the local variable
   `value` (4). The TMP102 reports sixteenths of a degree, so 31.25 × 16
   gives 500. The OLED stays blank until the program draws the first sample.

![Paused after the sensor read with 31.25 °C in Inputs and value equal to 500 in Locals.](images/studio-pico-debug.png)

4. Click **Continue** to reach the second sample at 1000 ms. In **Inputs**,
   double-click **TMP102 0x48 Connected** to change Yes to No. Click
   **Step over**. Check that `status` is nonzero. A failed read makes the
   previous temperature unreliable.
5. Click the original gutter mark to remove it. Click **Continue** and
   open Console. Expect `31.25 C`, two unavailable readings and then
   `12.5 C` and `27 C`. The scenario reconnects the sensor at 3000 ms.
6. Click **Stop**. Choose **View → Simulator → Save combined replay**.
   Save as `experiment.trace` beside the source. Choose that file in
   **Project settings → Hardware**, save settings and press F5. Compare
   the five readings with your debug session.
7. To share the experiment, choose **Project → Save shared project
   configuration**, review and save. Copy the project folder without
   `.cvmstudio` or build outputs and run the copy. To repeat the tutorial
   from the beginning, select `thermometer.trace` again.

### Record and replay input

Pause Debug on a simulated board. Inputs lists the attached models' current
controls and bounds. Double-click to change a value or inject a disconnect
or timeout. Connected and Timeout toggle immediately. The quick temperature
field controls TMP102 when both sensors are present. Use Inputs to adjust
either device. Changes are disabled after termination until Restart.
**View → Simulator → GPIO input pins** sets the virtual input bits individually.
These bits do not add board mappings. The user button preset sends kind 1,
source 2, value 65 to the events example. Other event meanings are defined
by the application. View → Simulator → GPIO input mask takes a word such as `0x20`.
Inject event takes three numbers (kind, source, value). Advance milliseconds
moves virtual time. Devices, Events and History use the debugger transcript.

Expand **Advanced simulator controls**. **Record inputs** starts enabled. Toggle it to pause and resume recording.
The Save count tracks interactive changes. An asterisk indicates unsaved
inputs. Build, Run and project settings preserve them. Restart, another
board debug session or switching projects moves unsaved inputs to **View →
Simulator → Previous unsaved recordings** in memory. Studio prompts on exit.

**Save input trace** writes interactive changes only. **Save combined replay**
also includes the scenario loaded by the debugger. At equal milliseconds,
original events run first, then edits in entry order. The simulator accepts
256 changes per file. Save a new file under the project, select it under
**Project settings → Hardware** and press Run. Neither format captures
debugger steps, manual clock advancement or guest state.
Replay applies changes by virtual time, so execution between two stops at
the same timestamp may differ. See [trace format](simulation.md#trace-files).

## Toolbar and output reference

### Toolbar

| Button | What happens |
| --- | --- |
| New | Start a C document or add files to the open project. |
| Open | Select an individual file. A project stays open. |
| Save | Write the active document. Choose a name for an untitled file. |
| Build | Compile, link, verify and publish the selected configuration. |
| Run | Build a temporary image and run it immediately. |
| Debug | Build with source information and stop at entry. Requires the Debug build type. |
| Continue | Resume until a stop, pause request or program exit. |
| Step into | Advance by source line, entering a called function. |
| Step over | Advance by source line, stepping over calls. |
| Stop | Cancel a build, terminate a running program or close a debugger session. |

### Output tabs

Console, Build and Problems are the normal output tabs. During a debug
pause Studio shows Console, Debugger, Stack, Breakpoints and Watches.
Device simulations also show Inputs. References appears on a search,
Stderr on error output and Check on **Build → Check buffers**.
**View → Output** can open a hidden tab at any time.

Problems lists source locations from the latest check or build. The column
heading identifies the producer. An edit clears outdated results. Background
checks leave the cursor alone. Explicit checks show Problems for source errors.
Double-click a row or select it and press Enter to jump to the source.

Choose **View → Output** to reach any tab. The entry below the tabs
accepts program input during Interactive input and debugger commands while
paused. The status strip shows the session state, one-based cursor position,
selection length, UTF-8 encoding and line ending.

| Tab | Contents |
| --- | --- |
| Console | Standard output from the guest program. |
| Build | Compiler and linker messages, verification results, memory limits, elapsed time and diagnostics. |
| Debugger | Commands, responses, stops, memory and register displays. |
| Stderr | Standard error from Desktop VM Run. |
| Check | Background checks of unsaved buffers. |
| Problems | Source diagnostics from the latest check or build. Double-click to go to a location. |
| References | Text matches across project files. Double-click to open a match. |
| Stack | Calling frames. Double-click or press Enter to inspect a frame. |
| Breakpoints | Installed locations, enabled state, conditions and hit counts. |
| Watches | Expressions evaluated at each pause. |
| Inputs | Simulated I²C controls, values and permitted ranges. |

## Menu reference

Studio groups related commands into eight menus. Unavailable commands
are dimmed. The application menu on macOS contains Preferences and Quit.

### File

| Command | Use |
| --- | --- |
| New header file | Start a blank standalone header or preselect C header in the project file dialog. |
| New file / Open file | Start an untitled file or, in a project, choose file type and membership. Open leaves membership unchanged. |
| Open recent / Open examples | Revisit files and projects or start an editable example copy. |
| Close file / Close all files | Close tabs, prompting for unsaved changes. Project members stay in the build. |
| Save / Save as / Save all | Save the active document, choose another path or save all edited tabs. |
| Compare with disk / Reload from disk | Review external changes or reload the saved text. Reload resets undo history and breakpoints for that file. |
| Preferences | Change editor, startup, shortcut and project folder preferences for your account. |
| Quit | Stop execution and exit after resolving unsaved changes. |

### Edit

| Command | Use |
| --- | --- |
| Undo / Redo | Move back or forward through the selected document’s edit history. |
| Cut / Copy / Paste / Delete / Select all | Work with text and the clipboard. |
| Find / Find next / Find previous | Open the current-file search and cycle through matches. |
| Find in files / Search and replace | Search across open tabs or just the current editor. Preview before Replace all. |
| Go to line | Jump to a one-based line number. |
| Indent / Unindent | Shift the current line or selected block by one level. |
| Toggle comment | Add or remove C block comments line by line. |
| Trim trailing spaces / Line endings | Remove trailing whitespace or choose LF or CRLF for the next save. |
| Bookmarks | Toggle a mark or move to the next one in this file. |
| Go to definition / Find references | Locate a function or list name matches in References. |
| Complete name / Show signature | Complete a prefix or read a function declaration and its nearby Doxygen text. |

### View

Toggle Toolbar, Status bar, Project sidebar, Target and locals, or Output
panel. Open Simulator and Console commands from this menu. **Output**
selects a tab and reveals the panel. **Next file** and **Previous file**
cycle through tabs. Zoom in, Zoom out and Reset zoom adjust the font for
this session. Reset window layout restores hidden panels and divider sizes.

### Project

| Command | Use |
| --- | --- |
| New project | Set the name, location, target, build type and starter. Examples are available under File → Open examples. |
| Open project / Open recent project | Choose a JSON definition or return to a recent project. |
| Close project | Close the project and retain independent documents. |
| New file / Add existing file / Add current file | Create a member, register a source or header inside the project folder or add the selected document. |
| Rename current file / Remove from project | Rename a member or exclude it while keeping its file on disk. |
| Create project from file | Copy the active source into its own new Desktop VM project. |
| Project tree / Project settings | Open a member by path or edit target, build, execution, linker and hardware settings. |
| Save shared project configuration | Preview and save portable requirements in the project file. |

### Build

| Command | Use |
| --- | --- |
| Check buffers | Run the frontend against unsaved source. |
| Build standalone executable… | [Export a Desktop VM project](#standalone-desktop-executables) as a single executable. |
| Build / Rebuild / Clean | Compile and verify, rebuild from scratch or remove recognized artifacts for the selected configuration. |
| Run / Stop | Run the project or standalone source, or stop the active job. |
| Install application / Install and run | Review and save a hardware build in flash. |
| Manage installed applications | Inspect flash and startup settings. |
| Pico 2 USB port | Change or clear the port for this Studio session. |
| Hardware Device Monitor | Connect to [physical hardware](#hardware-device-monitor) by serial port. |
| Run current file | Run just the selected source using its file settings. The default is Desktop VM. |
| Next diagnostic / Previous diagnostic | Visit compiler messages with recognized source locations. |
| Build type / Target | Choose Debug or Release and select a target for the project or standalone file. |

### Debug

Choose **Debug Pico 2 over USB…** to [debug a RAM image on the board](#source-debugging-over-usb).
Use **Start debugging**, **Continue**, **Stop**, **Step over** and
**Step into** as on the toolbar. Set gutter stops with **Toggle breakpoint**
and remove them with **Clear all breakpoints** before starting a session.
The watch commands below are grouped in **Debug → Watches**.

| Command | Use while debugging |
| --- | --- |
| Watch selected local | Add the selected name to Watches. |
| Pause | Request a stop after the current Continue interval. |
| Run to cursor | Continue to the selected executable line at this call depth or shallower. |
| Conditional breakpoint | Stop at the cursor when the expression evaluates true. |
| Add expression | Display an expression in Watches. |
| Add fixed-point watch | Enter an integer expression and the number of fractional bits from 0 to 31. |
| Watch writes | Stop when the program writes to the named object. |
| Set value | Enter an assignment in the selected frame. |
| Memory | Enter a VM memory offset and byte count, for example `0 32`. |
| Step out | Finish the selected call and return to its caller. |
| Step instruction | Execute one VM instruction. |
| Restart | Reset execution for another pass through the current program. |
| Clear expressions | Empty Watches. Use `unwatch` separately for data watches. |
| Registers / Disassemble / Globals | Show VM registers, instructions or global variables in Debugger. |

### View → Simulator

| Command | Use with a simulated target |
| --- | --- |
| Advance milliseconds | Move the virtual clock by the entered interval. |
| GPIO input mask | Set simulated digital inputs with an integer mask. |
| Inject event | Enter event kind, source and value. |
| Devices / Events / History | Inspect attached devices, pending events or past simulator operations. |
| GPIO input pins | Set individual virtual input bits. |
| Save input trace | Export acknowledged input changes for replay. |
| Save combined replay | Merge the loaded scenario and recorded changes. |
| Previous unsaved recordings | Save a recording retained from an earlier session. |

### View → Console

| Command | Use |
| --- | --- |
| Load stdin | Load a UTF-8 text file into Program input before starting. |
| Send EOF | Close the input stream of an interactive program. |
| Clear / Copy / Save as | Clear, copy or save the retained Stderr text when that tab is selected. Otherwise these commands act on Console. |

### File → Open recent

Choose from the last ten files and ten projects. A missing entry offers removal.
**Remove from list** forgets a path and leaves its files in place.

### File → Open examples

Each item opens the named working copy or creates it on first use.
Use **Project → New project → Copy an example** to make another independent copy.

| Items | Exercise |
| --- | --- |
| desktop / resistor / parts / maze | Desktop greeting, input validation, inventory report and route finding. |
| graphics / readout (Displays) and basic-graphics / basic-readout (BASIC) | Draw an OLED frame or format sample numbers. |
| thermometer / tmp102 / ssd1306 | Simulated temperature display, TMP102 sensor and OLED. |
| weather / emc2101 | Feather weather example and EMC2101 sensor. |
| counter / hello | Multiple translation units and a simulator greeting. |
| led / timer / events | GPIO, virtual time and injected events. |

### Developer Tools

**Simulated Device Monitor…** opens a [local monitor](#simulated-device-monitor)
with simulated flash. Use it to test installation, reboot and autorun without a board.
For ordinary source debugging, select **Pico 2 (Simulator)** and press F6.

### Help

**Studio manual**, **Getting started** and **Keyboard shortcuts** open this
guide. Welcome and Help offer **C · Pico 2 thermometer** for the simulated
thermometer and **BASIC · Pico 2 Blink** for the LED walkthrough when BASIC
is installed. **Debugger**, **Simulator** and **Compiler** open companion manuals.
**Runtime library** groups Desktop C library, Floating point and Fixed-point math. **About** shows version information. **Copy diagnostic report**
copies environment details, display size, target, build type and diagnostic
count. Review it before sharing. It excludes source, arguments, file paths
and console text.

## Keyboard shortcuts

These are the default bindings. On macOS use Command instead of Ctrl for
file commands, clipboard actions, zoom, Find, Go to line and Search and replace. Other Ctrl bindings
below use Control. Some keyboards require Fn for function keys.

| Keys | Action |
| --- | --- |
| Ctrl+O / Ctrl+S | Open a file / save the current file. |
| Ctrl+F / Ctrl+G / Ctrl+H | Find / go to line / search and replace. |
| Enter / Shift+Enter | Next / previous match in the Find bar. |
| Escape | Close the Find bar or search dialog when it has focus. In the main workspace, stop the active session. |
| Ctrl+Tab / Ctrl+Shift+Tab | Next / previous open tab. |
| Tab / Shift+Tab | Insert indentation or indent a selection / unindent. |
| Ctrl+Space | Complete a name in source. |
| Ctrl+N / Ctrl+W | New file / close file (Ctrl+W in Locals adds a watch). |
| Ctrl+Shift+O / Ctrl+Shift+S | Open project / Save as. |
| Enter | Submit the command field, select a Stack frame, edit a selected local or search offline Help, depending on focus. |
| F1 | Look up an OLED drawing call under the cursor. Otherwise open Studio help, or debugger help when paused. |
| F5 / F6 / F7 | Run or continue while paused / debug / build. |
| Shift+F5 / Ctrl+Shift+F5 | Stop / restart the debugger. |
| Ctrl+F10 | Run to cursor while paused. |
| F3 / Shift+F3 | Find next / previous. |
| F8 / Shift+F8 | Next / previous diagnostic. |
| F9 | Toggle a saved breakpoint before Debug or while paused. |
| Shift+F11 | Step out. |
| Ctrl+Shift+F | Find in files. |
| Ctrl+Z / Ctrl+Y | Undo / redo. Use Command+Z and Command+Shift+Z on macOS. |
| Ctrl+X / Ctrl+C / Ctrl+V / Ctrl+A | Cut, copy, paste or select all. |
| Ctrl+plus / Ctrl+minus / Ctrl+0 | Zoom in, zoom out or reset zoom. |
| Ctrl+Q | Quit. |
| F10 / F11 | Step over / Step into. |
| F12 | Go to definition. |

Use **File → Preferences → Shortcuts** to remap Run, Debug, Build, Next
error, Step over, Step into and Stop. Choose a different key for each action from
F2 through F11 or Escape. Save and restart. F1 and F12 are reserved. Remapping F3 or F9 takes precedence over its default use.
Use **Edit → Undo** and **Edit → Redo** for platform-independent access
to the editor history.

## Troubleshooting Studio

| Symptom | What to check |
| --- | --- |
| Studio fails to start | From a checkout, check `python -m tkinter` and run the built launcher in a graphical session. With a package, keep all extracted files together and run the executable with `--self-test`. |
| The picker shows only JSON | Use File → Open file for a source. Project → Open project accepts a manifest. To include a file in the build, use Project → Add existing file. |
| An example opens my edited copy | Use Project → New project → Copy an example with a fresh destination. Check the [project folder](#default-project-folder) if earlier work seems missing. |
| Cannot create a project | Choose a new directory name under a writable parent. Check the folder in Preferences and available disk space. |
| My changes cannot be saved | Use [Compare with disk](#resolving-external-changes) for source changes. Reopen if the manifest or local settings changed externally. |
| Debug is unavailable | Select a C file or project, stop the active task and switch Build type to Debug. |
| A breakpoint is inactive | Choose an executable statement, check Breakpoints, and try Debug optimization -O0. A line shared by multiple translation units can be ambiguous. |
| A command appears to do nothing | Check the status strip and Debugger transcript. Pause first for inspection commands. Send one line of at most 253 UTF-8 bytes. |
| No input reaches the program | For fixed input, fill Program input before Run or Debug. For live input, enable Interactive input and type below the output. |
| A run never finishes | Send EOF if it is waiting for input, or press Stop. Check the loop before raising the instruction budget. |
| The linker cannot find a symbol | Check the source list, target library defaults, library order and project-relative paths. Read Build for the unresolved name. |
| Clean refuses a modified output | Move the unrecognized file aside. Retry Clean or Build. Keep the adjacent receipt with any outputs Studio manages. |
| The target change fails | Clear incompatible simulator devices, pins, trace and service requirements together in Project settings. |
| The thermometer says sensor unavailable | The third sample in the bundled trace intentionally disconnects the sensor. For other failures check the trace, device and address. |
| A tab or panel is hidden | Use View → Output or toggle a sidebar. Drag a divider to enlarge a pane. |
| Pico serial connection fails | Check [USB troubleshooting](#usb-troubleshooting), especially Linux group access after a power cycle. |
| A guest file operation fails | Check the path and permissions. Review [host file access](#host-file-access) before granting it to trusted code. |

If a problem persists, include the steps, expected result and the first
relevant error with **Help → Copy diagnostic report**. Review any extra
logs for personal paths or sensitive data before sharing them.

## Frequently asked questions

**Why does F5 run a different file?** When a project is open, F5 builds
the project even if you are reading an independent file. Choose **Build →
Run current file** for the active source. Close the project to debug that
file independently.

**Do I need a development board?** No. Desktop VM runs on your computer.
Choose **Pico 2 (Simulator)** to run embedded code locally. **Pico 2 (Hardware)**
runs it in RAM on a physical board over USB. To install a program in flash,
use **Build → Install application…**.

**Where did my executable go?** Single-file builds are temporary. To retain
a build, create a project. Project Build saves a VM image in the selected
configuration directory. Run and Debug use temporary images. The saved
`.cvm` file needs a compatible CVM runtime.

**Why does a successful Check still leave a build error?** Check reads
unsaved source. Build also applies the project options, links all units
and verifies the image.

**Can I switch projects while stopped at a breakpoint?** End the debugging
session with Stop, then use Project → Open project or File → Open recent. Pause keeps the session active.

**Can I keep personal settings out of version control?** Yes. Share
`project.json` and project files. Keep `.cvmstudio` private. See
[configuration locations](#configuration-locations) for the override rules.

**How can I return to the shipped example?** Create another copy from the
template. Keep the earlier directory until you have checked your changes.

## Configuration locations

Studio keeps two editable settings directories. Both use UTF-8 JSON.
The user directory depends on the operating system.

| Operating system | New project defaults |
| --- | --- |
| Linux | `~/.config/cvmstudio/` |
| Windows | `%APPDATA%\cvmstudio` |
| macOS | `~/Library/Application Support/cvmstudio/` |

**Upgrading from an earlier version.** Close older copies of Studio first.
On first use the tools rename the previous user directory from `cvmbench`
to `cvmstudio` in the same location. Opening a project moves its
`.cvmbench` directory to `.cvmstudio` in the same way. This preserves
preferences, themes, installed packages and recovery files. If both names
exist, the new one wins and the old directory stays untouched. Studio
skips symbolic links at the old location. Keep both directory names out
of version control. Older releases continue to use the old names.

**User defaults.** Choose **Project → New project** with the suggested target and build type or use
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
The desktop and hello templates use their own targets. Bundled examples
retain their own known working configurations.

**Current project.** The defaults starter copies user settings to
`.cvmstudio/settings.json` beside `project.json`. Changing user defaults
later has no effect on existing builds. The target and build type selectors,
and the settings dialog update this local file.
The CLI reads it too. A manifest with a different name such as
`weather.json` uses `.cvmstudio/weather.json.settings.json` so multiple
projects in one directory stay independent.

`project.json` remains the shared project definition. It owns the primary
source, additional sources and headers. It supplies the original project
values when local settings are absent. Local keys override matching
project values. Inside `build`, individual lists are replaced as a unit.
Use the Project menu or edit the shared JSON for source membership.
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

## Work outside the example picker

Choose a new directory for a fresh copy. Studio refuses to overwrite an
existing directory. You can also open an existing simulation project by path.
Only open trusted projects. Building and running use the local SDK.

```sh
bin/cvmstudio path/to/hello.c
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

## Subject index

- **A** — [Arguments](#desktop-console), [appearance](#appearance), [archives and libraries](#work-outside-the-example-picker)
- **B** — [Bookmarks](#edit), [breakpoints](#reading-the-breakpoint-gutter), [build types](#targets-and-build-types)
- **C** — [Clean](#building-a-project), [commands](#menu-reference), [console](#desktop-console), [copy a project](#move-or-share-a-project)
- **D** — [Debugging](#source-debugging), [default folder](#default-project-folder), [diagnostics](#troubleshooting-studio)
- **E** — [Editor](#source-tools), [EOF](#try-interactive-input), [examples](#file--open-examples), [external changes](#resolving-external-changes)
- **F** — [Files](#project), [find](#source-tools), [fixed point](#fixed-point-projects)
- **G–H** — [Go to definition](#checking-and-navigating-unsaved-code), [help](#use-offline-help), [host files](#host-file-access)
- **I–K** — [Input](#desktop-console), [installation](#desktop-setup), [JSON](#editing-project-json), [keys](#keyboard-shortcuts)
- **L–M** — [Library order](#work-outside-the-example-picker), [locals](#follow-the-first-purchase), [maze](#maze-solver), [moving projects](#move-or-share-a-project)
- **N–O** — [New project](#your-first-program), [OLED](#simulator-instruments), [output tabs](#output-tabs)
- **P** — [Parts](#parts-shopping-list), [preferences](#preferences-and-workspace-restoration), [project settings](#project-settings)
- **R** — [Recent](#file--open-recent), [recovery](#resolving-external-changes), [resistor](#resistor-color-codes), [run](#building-a-project)
- **S** — [Search](#source-tools), [shortcuts](#keyboard-shortcuts), [simulator](#simulator-instruments), [stack](#follow-the-first-purchase)
- **T** — [Targets](#targets-and-build-types), [themes](#appearance), [toolbar](#toolbar), [traces](#simulator-instruments)
- **U–W** — [Undo](#edit), [view](#view), [watches](#stop-only-on-a-large-purchase), [workspace](#run-a-working-example)

[Return to contents](#contents)

### Board HAL verification

New board projects enable **Linker → Discard unused sections**. Enable it
in older projects when including `hal/board.h` so unused helpers do not
require extra native services. Verification still rejects calls to missing
services. Pico 2 supports both toggling and reading the onboard LED
on GP25. It has no mapped user button. Check the target and service ID in Build output.

### Check installation

Choose **Help → Check installation** to check native tool versions, required
files and writable folders. This stays offline. Use **Copy diagnostic report**
for a summary of your environment. For an incomplete download, extract the
whole package again into a fresh folder. If the launcher itself cannot start,
use the [installation troubleshooting guide](install.md#troubleshooting).

## Using a separate SDK and mixing languages

The standard install is self-contained. To select a separate trusted SDK
for one session, start `cvmstudio --sdk "/path/to/SDK"`. The path points
to the directory containing bin and lib. Add `--capabilities` to inspect
available languages without opening a window.

With a BASIC-capable SDK choose **File → Open examples → BASIC → basic**.
Run the example to print 42. In Debug, step into shift.c and then back
into the BASIC function. **File → New BASIC file** starts a program
outside a project or creates a module inside one. The file extension
selects the compiler. See [the BASIC guide](basic.md) for
the supported statements and limits.

### Create a BASIC project

Choose New project, select the target and set Language to BASIC.
Single-file application creates a greeting. Multi-file application
calls a function in a second .bas file. For either Pico 2 target choose
Blink LED to use only the onboard LED. Debug is the recommended first build.
Use F5 to run or F6 to debug. Ctrl+Space completes BASIC keywords and
device names. Return after a block opener indents the next line. Return
after NEXT, END IF or LOOP aligns the terminator.

An older SDK may offer only the legacy mixed-language example. Select an
SDK advertising structured_basic to use the new templates.

### Interactive desktop input

Desktop BASIC starts with **Interactive input (Run and Debug)** enabled. Leave
the preloaded input empty, Run or continue from a breakpoint, then type in
the Console entry and press Enter. During debugging, the entry switches from
commands to program input when requested. Use at most 255 bytes per debug
line. Send EOF to end the stream. For repeatable tests put one answer per
line in the desktop input panel. This takes priority over interactive input.
A numeric INPUT rejects malformed answers. Exhausting input reports an error
so a missing answer can be distinguished from a genuine zero.

### Choosing BASIC for a project

Use **New BASIC file** on Welcome for a quick desktop experiment. For a
project, choose BASIC in New project and select a template, import source
files or copy a BASIC example. Imports keep the first BASIC file as the
entry source. Example copies retain their own target. The shared project.json
can specify `"language": "basic"` or `"language": "c"`. Older projects infer
the default from the entry file. While New project is open, returning to
a target and language restores the template last selected for that pair.
Closing the dialog discards these temporary selections. New file opens a matching module template.
Switch the file type to add a C helper or header to a BASIC project. The
compiler for each file still follows its extension.

### Finding program output

The Console tab shows program output. The Debugger tab shows commands and
stops. Select Console after starting the debugger to keep watching output
as you step or continue. F10 is Step over and F11 is Step into by default.
Studio consumes assigned shortcuts. On Linux, use the mouse to open menus
when F10 is assigned to Step over.
Earlier screenshots show Next and Step respectively. Saved shortcuts still work.

### Starting another project

New project suggests MyProject, MyProject2 and so on, skipping existing
folders. Choosing a different location keeps any name you typed. Studio
never reuses an existing directory for a new project.

After a successful debug run, you can still inspect the result or Restart.
Choosing New project, Open project, Open recent project or Close project
ends the completed session first. Stop a running, paused or failed session
explicitly before switching. In 0.1.2 use Stop even after a successful run.

### Returning to the editor after debugging

When the guest halts, Continue and the step commands are disabled. You can
inspect the last state and select Console to read program output. Use
**Restart** (F6 by default) to debug from entry or **Edit** (Escape) to
close the session and return to the source. **Run** (F5) ends the session
and runs the program without breakpoints. If you explicitly debugged over
USB from a simulator project, choose Edit and select the intended target
before running. A successful exit also allows direct project switching.

### Choosing a language for new projects

Under **File → Preferences → Projects**, choose **Last used**, **C** or
**BASIC**. Save to apply the choice to the next wizard. Last used starts
with C and remembers the language of the last project you created on this
computer. Cancelling the wizard or opening an existing project leaves it
unchanged. You can override the selection in any new project. Older SDKs
without BASIC support offer C only. Hardware still requires explicit selection.

Restart starts a fresh Console and Stderr while retaining the debugger
transcript, selected output tab and breakpoints. Use View → Console → Save as
before restarting to keep the previous output. Continue and Step preserve
output from the current run.

### Debugging a Release build

Choose Debug on the toolbar, Debug → Start debugging or F6. For a Release
project or individual file, choose **Switch to Debug and start** to change
the build type and start source debugging. Cancel keeps Release selected
and starts nothing. The change uses the normal build selector. Select Release
again before producing an optimized build.

### Reading source stops

The first source pause after launching Studio shows a short explanation of
Continue and Step over with your configured keys. The program waits at
entry before running to a later breakpoint. You can continue immediately.
**Dismiss** hides the hint for this session. **Don't show again** saves
the choice on this computer when Studio saves its window state. Choose
**Help → Restore debug entry hint** to show it on the next debug session.

When a program pauses, read the file and line in the status bar. The
Debugger tab includes the breakpoint number when hit and the source
statement when available. Without a source location, use the program
counter (PC). Select **Debug → Show VM details** to reveal the original
startup instruction count, command prompt hint and instruction history. Toggle it again to collapse those details.
Errors and traps stay visible. Type help in the debugger entry and press
Enter to list commands. The entry also accepts guest input when requested.

### Session shortcuts

During a pause, use Continue (F5), Restart (Ctrl+Shift+F5) or Stop
(Escape). After exit, the Debug menu shows Restart with your Debug shortcut
(default F6). Both Build and Debug show Edit with your Stop shortcut
(default Escape). Run (F5) starts a normal run. Ctrl+Shift+F5 and Shift+F5
remain available for restarting and closing a session.

### Pico 2 simulator indicator

The board illustration shows the simulated onboard LED. GP25 HIGH means
on and GP25 LOW means off. A dash means there is no reading yet. This is
a schematic status display. Use the wiring table for pin locations. The
Outputs high list includes the other active outputs. Enable Real-time
delays (Run) or break on the delay to inspect a single Blink transition.

### Help while creating a project

In New project, choose **Help** or press F1 without closing the form.
The explanation follows the selected target, language and template.
Close the explanation to continue with the same name and settings. For
a copied example the example provides its own target and build settings.
After creating the project, choose Help → Tutorials for a walkthrough.

### Reading long breakpoint details

The two-line area below Breakpoints shows the reason first and uses
project-relative paths. Select a row and press **F2** or click its details
to read the full path and condition without shrinking the table.

## Interactive C and BASIC

From Welcome, click **Interactive** or choose **View → Output → Interactive**.
Neither route requires a file or project.
When launched from Welcome, use **Welcome** to return without creating a
file. With a document open, use **Expand** and **Show editor**. The prompt
is independent of projects, editor contents, Run and Debug. Choose BASIC
or C in the panel. **Desktop VM** runs on this computer, **Pico 2 (Simulator)**
uses simulated devices and **Pico 2 (Hardware)** uses the USB board.
Type in the lower input area. Press Enter to send, Shift+Enter to add a
line, or Up and Down to recall input. Try PRINT 6*7 in BASIC. The answer
appears above the prompt. Use :help for commands or :export followed by
a new file path to keep the work.

Change language or target between commands. If prompted, choose **Yes**
to save the current session and drafts, **No** to discard them or **Cancel**
to stay. Switching keeps the transcript and clears the input, variables,
functions, unfinished submissions and recall history. Returning to a target
never replays code automatically.

Interactive highlights C and BASIC errors using the theme's error color.
Single commands omit line numbers. Multiline errors count from the start
of your input, and **:load** errors use the original file and line.
See [Reading diagnostics](repl.md#reading-diagnostics) for examples.

Studio offers to save changed source before closing. VM memory is temporary. See the [interactive guide](repl.md).

Type **:debug** to pause on the next executable input. Definitions leave
the request armed. Choose **Cancel debug** to disarm it. Use **:step**,
**:next**, **:locals**, **:where** and **:continue** there. For example,
**:break 1:2** targets line two of the first accepted submission.

**Pico 2 (Hardware)** in Interactive requires CELL1 firmware. Stop other
board programs first. Disconnect Interactive before using project Run or Debug
on that USB port. See [the RAM session walkthrough](repl.md).

Choose **Session → Debug source file…** to load trusted prompt submissions.
If Studio detects existing declarations, choose **Cancel** to keep working,
**Start fresh and load** to clear the session after the save prompt, or
**Load into current session** to keep existing state. In the last case,
earlier lines can run before a duplicate stops the file.

Use **Continue** to finish the current call, then **Review file…** to check
the pending lines. **Resume file** runs the rest. After a compiler error or runtime fault,
check any device effects. **Repeat failed row…** previews the failed submission before repeating it.
[Edit and retry…](repl.md#edit-a-failed-file-submission) lets you correct
one submission without repeating successful rows. **Skip** leaves it out.
If a correction fails, reopen **Edit and retry…** to revise the last edit
or choose **Restore original**. Use `:history` to review rejected attempts.
Starting in Studio 0.1.16, saving a rejected correction preserves it as an inactive
draft. Sessions with these drafts use CVMREPL3. Save a separate copy if you
also use an older Studio. Keep the original variable name in a corrected
declaration so the following lines can use it.

Open [Variables](repl.md#variables-panel) for persistent integer values.
While paused, inspect parameters in **Locals** and signatures in **Functions**.
Drag the dividers to resize the panes. Right-click a variable to copy its
name, type or value.
On USB check `:board` for GVALUE1 between submissions and GWORD1 at a pause.

When [replaying a saved session](repl.md#resume-or-replay), check the row
counts. **Include remaining** selects unsubmitted rows and leaves rejected
and skipped rows inactive. Confirm the port before replaying on hardware.
If you correct a failed variable
initializer, keep its declaration when saving or exporting the session. Choose
**Discard remaining** to keep the session without executing more lines.
See [file recovery](repl.md#recovering-a-loaded-file-after-a-runtime-fault).

Interactive has its own **Session** menu for opening and saving sessions,
exporting programs and saving the transcript. Review the selected target
before replaying source. The simulator shows the LED and virtual clock.
On hardware use **Connect**, **:board** and **Disconnect** to check
firmware and release the port. **:help**, **:history**, **:vars** and **:details** work offline.
After a fault use [Review and replay](repl.md#recovering-a-session).
For an interrupted paste choose **Session → Recover paste…**.

Use **Source** in Interactive to toggle a breakpoint by clicking
a numbered line. **Debug next**, **Step into**, **Step over**, and
**Continue** act on the prompt and leave unsent input intact.

Choose **Help → Interactive guide** or the **Help** button in the panel for
a [first session](repl.md#first-session). **Examples** inserts editable code
for the selected language and target. Review it and press Enter to execute.

To keep an experiment, finish the prompt input and choose **Session →
Create project from session…**. You can also open an unsaved source file
or copy the generated program. Preview the source, click rows to exclude
experiments and choose helpers or a single main body. See [conversion and hardware precautions](repl.md#from-an-experiment-to-a-program).

In a narrow Interactive pane, open **More** for actions that no longer
fit. The menu uses the same enabled states as the full toolbar. Source
and Locals collapse when resizing would crowd the transcript. Widen the
pane to restore them or use Expand and choose the desired view.

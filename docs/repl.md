# Interactive C and BASIC

## First session

Choose **Interactive** on Welcome or **View → Output → Interactive**.
Select BASIC or C and **Desktop VM**. Try these steps in a fresh session.

1. Choose **Examples → Arithmetic**. Check the input, then press Enter.
   The answer is 42. Examples never run until you submit them.

2. Submit **Variable · define**, then **Variable · use**. The value
   persists across submissions. Use **:vars** to inspect declarations.

3. Submit **Function · define**. Click **Debug next** and submit
   **Function · call**. Use **Step into** until you reach the return
   statement. Locals shows n = 21. Enter `n * 2` while paused for a
   read-only preview of 42, then click **Continue** to finish the call.

4. Choose **Session → Save Session** before switching targets if you
   want to keep your work. Switching starts a new session.

5. Choose **Pico 2 (Simulator)**. For C submit the board header example
   first. Submit **LED · toggle**, then **LED · read**. Expect GP25
   high and the value 1. Toggle again to turn it off.

6. With the [resident monitor](pico2.md) installed, select **Pico 2
   (Hardware)** and connect. Confirm the port and check **Board information**.
   Repeat step 5 on the actual board, including the header in C.
   Click **Disconnect** to release it. These steps use RAM only.

The top editor toolbar controls files and projects. Use the buttons inside
Interactive to work with the prompt. Choose **Welcome** to return to the
launcher. With a document open, choose **Show editor** for split view
and **Expand** to focus on Interactive.

## Session contract

A session owns one language, one target and a private journal. Blank input
at the primary prompt does nothing. A draft can span lines. Compilation
and linking prepare a candidate. A rejected candidate never enters history
or runs code. After the VM accepts a cell, its effects persist, even if it
later traps. Never retry an uncertain execution automatically.

The workstation owns source, objects and symbols. The target owns RAM and
device state. Each new entry starts with a fresh stack. Older statements
are never called to reconstruct state. Reset discards the session.
The journal test separates pending, committed and independent input.

## Token boundaries

The shared ANSI C scanner helpers return source spans without advancing
the caller on a failed match. The C scanner and preprocessor preserve
original case and physical columns. The span regression checks underscores,
digits and a keyword prefix beside an operator.

### BASIC lookahead

BASIC scans names, decimals, doubled-quote strings and punctuation without
parser state. The parser consumes spans and handles errors and conversion.
The mixed-case test uses NOT2 as a variable and an escaped quote.

## VM lifetime

The stepping API cvm_start_cell validates a candidate and retains the
previous data prefix. The caller must supply the exact previous data size
and preserve its layout. Only appended data is initialized. Automatic
locals and temporary register values have no lifetime across entries.
Tests cover fresh results, invalid entry points and oversized prefixes.

## Incremental linking

Use `cvmld --session ENTRY NEXT.cvr -g CELL.cvmd [PREVIOUS.cvr] CELL.cvo [archives...]`.
CVR1 retains all selected objects in order, including library members.
Only the new input is compiled. The linker resolves the complete ordered
image each time. Earlier data offsets and instruction indices remain stable.
Optional --gc-sections prunes unused private helpers and archive sections before appending. Commit the candidate only after validation.
Tests check the second entry PC, retained symbols and growing data extent.

## BASIC prompt

Run `bin/cvmrepl` (or `python bin/cvmrepl` on Windows) with the installed SDK.
Python 3 drives the actual compiler, linker and a private hosted VM over
the existing monitor protocol. No named application or user flash file is used.

```basic
DIM x AS INTEGER
x = 21
FUNCTION twice(n)
    RETURN 2 * n
END FUNCTION
PRINT twice(x)
```

Expect 42. A bare expression also prints its value. Prompt variables are
integer globals. Other types can be used inside routines where supported.
Use :cancel to discard an unfinished block and :quit to exit. The desktop
session uses 128 KiB RAM and a 128 KiB image limit, 2048 register words and
256 frames. Long-running or excessive-output entries require a reset.
Piped input returns failure if any submission failed. The counter and
recovery tests check no replay and recovery after syntax and link errors.

## C prompt

Start with `bin/cvmrepl -l c`. The prompt provides stdio.h. Enter one
declaration or statement at a time. Put the opening function brace on
the signature line or the following line. Balanced blocks and calls can span lines.

```c
int x = 21;
int twice(int n) {
    return n * 2;
}
twice(x)
x++;
printf("now %d\n", x);
```

A bare scalar expression uses %g for real values, %u for unsigned values and addresses, and %d for signed integers. For custom precision use
explicit formatting. Declarations use built-in scalar, simple pointer
or array types. Complex declarations belong inside functions or headers.
Use fresh names for definitions. Tests retain a pointer across cells and
ensure a duplicate definition cannot replace the old value.

## Working with sessions

| Command | Effect |
|---|---|
| :help | List commands |
| :history | Numbered accepted submissions, retained only in memory |
| :vars | Show variables and routines with their declarations |
| :type x | Inspect one declaration. Enter x separately to see its value |
| :load path | Execute trusted prompt-style source in order, one declaration or statement per input. Quotes around paths are optional |
| :resume | Run remaining file submissions after finishing the paused submission with :continue |
| :export path | Write a new standalone source program with an entry point. Existing files are protected |
| :reset | Release the old session and start empty |

Loading stops on the first error. Earlier effects remain. A full program
with main belongs in the normal editor. Exported source recreates effects
when run. It does not snapshot RAM. The export tests compile and run both
generated programs and compare their output with the interactive results.

## Reading diagnostics

Both the terminal and Studio report errors against the C or BASIC input
you submitted. Single-line errors omit line numbers. For example, after
`int x = 0;`, entering `print(x);` reports `Error: Unknown identifier 'print'`.
Enter `x` to display the value or use `printf("%d\n", x);` in C.

For a multiline submission, count from the first line of that submission,
including blank lines. A caret marks the offending token when its column
can be mapped reliably. For example, try this BASIC block.

```basic
IF 1 THEN
    PRINT missing
END IF
```

```text
Error: undefined variable 'missing' on line 2
    PRINT missing
          ^^^^^^^
```

With `:load`, a location such as `example.bas:12:` means line 12 of the
file, even inside a multiline routine. Fix the rejected submission before
continuing. Previous submissions remain active, so reloading the entire
file can repeat their effects. In the terminal, earlier program output
goes to standard output and diagnostics go to standard error. Studio uses
the editor theme's error background for the diagnostic and source excerpt.

## Simulated Pico 2

Run `bin/cvmrepl --target sim`. In BASIC enter `GPIO_TOGGLE LED_GREEN`,
then `DELAY_MS 250` and `:board`. Expect GP25 HIGH, 250 ms of virtual
time and one output write. Toggle again for LOW. In C include
`#include <hal/board.h>` and use `gpio_toggle(CVM_LED_GREEN);`.
The simulator keeps its device state between cells. Reset starts fresh.
Tests check repeated reads without additional writes in both languages.

## Studio

Choose Interactive on Welcome or use View → Output → Interactive.
Both routes work before opening a file or project. Select BASIC or C and
a target in the panel. Desktop VM runs locally. Pico 2 (Simulator) uses
virtual peripherals. Pico 2 (Hardware) connects over USB on the first submission.

The selectors are available whenever a command is not in progress, including
after errors. Selecting the current value does nothing. When asked to switch,
choose Yes to save the old session (including unsent input), No to discard
it or Cancel to stay. Cancelling the save also keeps the original session.
A switch releases the monitor and clears input, history and breakpoints.
The transcript remains visible. **Session → Reopen last session for this
target** remembers the last saved or opened file per language and target
until Studio closes. Reopening requires approval before replaying code.
Reset starts over with the same choices.

The Tk regression exercises the Welcome menu, confirms and cancels switches,
checks recovery after errors and verifies that the editor stays untouched.

## Source debugging at the prompt

Start a fresh BASIC prompt. Define the following three-line function.

```basic
FUNCTION twice(n)
RETURN n*2
END FUNCTION
```

Enter `:break 1:2` to stop on line 2 of submission 1, then enter
`twice(21)`. The prompt shows the original statement. Enter `:locals`
to see n = 21, then `:continue` for 42. Use `:history` for submission
numbers. Repeat a numbered `:break` to remove that point, or use `:break`
alone to clear all. Multiple active points use bounded single-stepping
on CELL1 and can be slower over USB. Continue again at a step limit.

While paused type `n` or `n * 2` for a read-only calculation using live
integer locals. Intermediate results wrap to 32 bits and division truncates
toward zero. Try `:hex n` or [compare values](#paused-arithmetic). Assignments and calls
are rejected. Studio keeps rejected expressions in the input for editing.
Use Out (`:out`) to return to the caller. Shift-click a source line or
enter `:until 1:2` to run to that line or a regular breakpoint.

In either language use `:debug` to stop on the next executable submission.
Use `:debug cancel` to disarm it.
Use `:step` to step into calls, `:next` to step over, `:where` to repeat
the current location and `:continue` to resume. These commands also work
in Studio's Interactive tab. They operate on the prompt's VM independently
of project toolbar actions. Local inspection covers live 32-bit integer
slots after the function prologue. Stepping stops after 4096 instructions
or three seconds, possibly inside generated code. The automated tests
check a call across cells, source position, argument and final output.

## Physical Pico 2

Run `:board` for separate execution, debugging, local and global variable
status. Older monitors may support stepping and parameters without paused
global reads. Continue and evaluate the global at the normal prompt.

Open **Session → Pico 2 firmware instructions…** to return here. To update,
save your work, disconnect and back up your board. Select **USB setup →
Firmware processor** and choose Arm Cortex-M33 or RISC-V Hazard3, then **Save monitor UF2…**. Unplug the non-wireless Pico 2, reconnect with BOOTSEL
held, then release it. Copy the selected UF2 to the RP2350 drive.
After reboot reconnect and verify the new capabilities using `:board`.

Keep a compatible CELL1 monitor or install the [Pico 2 monitor](pico2.md).
Check INFO for CELL1 and, for paused global inspection, GWORD1 (bundled in Studio 0.1.12). Close other programs using the serial port and
stop any running application. In Studio choose **Pico 2 (Hardware)** in
Interactive. The first submission opens the port. Alternatively use
`bin/cvmrepl --port /dev/ttyACM0` or `python bin/cvmrepl --port COM4`,
substituting the actual port. Use -l c for C.

1. In BASIC enter `GPIO_TOGGLE LED_GREEN`. Inspect the onboard LED.
2. Enter `PRINT GPIO_GET(LED_GREEN)`. Expect 1. Repeat the read and
   check that the LED stays on.
3. Enter `DIM n = 21`, then `:debug`, then `PRINT n * 2`. At the source
   pause enter `:continue` and expect 42.
4. Use **Reset** in Studio or **:quit** on the command line to release
   the port. CLI :reset starts another session on the same port.

The workstation sends the complete linked image to SRAM for each input.
This trades transfer time for simple recovery and unchanged flash slots.
Opening and closing a USB session resets volatile state and outputs.
Code you enter can still change external devices. A disconnect loses RAM.
Do not retry a command with uncertain effects without checking the device.
The endpoint test uses a pseudo-terminal, deterministic board I/O and
the firmware protocol to verify both languages, rejection of corrupt images,
preservation of RAM and an unchanged installed application checksum.

### Read the simulated LED

In BASIC use `PRINT GPIO_GET(LED_GREEN)`. In C include `<hal/board.h>`
and enter `gpio_get(CVM_LED_GREEN)` without a trailing semicolon.
GP25 starts at zero. After one toggle, repeated reads return one without
changing the LED or increasing the write count. Toggle again for zero.

### Leaving Studio

Closing Studio checks Interactive independently of editor tabs. Choose
**Yes** to save a `.cvmrepl` file, **No** to discard the work, or **Cancel**
to return. Cancelling the file chooser or failing to save also keeps Studio
open. The file contains the language, accepted source, pending lines and
unsent input. It excludes serial settings, VM memory and command output.
Wait for an outstanding command to finish before closing.

### Editing drafts

Shift+Enter inserts a newline. In multiline text Up and Down move the cursor.
Use Alt+Up and Alt+Down for history anywhere. Returning past the newest
submission restores the text you were typing. A C function can start with
`int twice(int n)` and put the opening brace on the next line. While Studio
shows **Continue block**, use `:help` without adding it to your code or
`:cancel` to abandon the block.

### Session menu

- **Save Session** writes up to 1 MiB of human-readable JSON. Treat this
  file as source code. It can contain sensitive literals.
- **Open Session** restores the language and runs the accepted submissions
  in order on the currently selected target. Review the file and target
  before confirming. Replay can repeat device writes. It stops at the
  first error and retains earlier effects. Use **Review and replay** to
  inspect unfinished or skipped rows. Drafts return without execution.
- **Export Program** creates standalone C or BASIC source for the editor.
  It includes an entry point and is unsuitable as input to `:load`.
- **Save Transcript** copies visible history including errors and output
  (the latest 2,000 lines). Review it before sharing.

This format does not capture memory, breakpoints or an instruction pointer.
Use `:load` only for trusted plain-text prompt submissions.

### Workspace and connections

From Welcome, Interactive opens expanded. **Welcome** returns to the launcher without creating a file. **Expand** hides editor controls again. The labeled **Target** inside
Interactive is independent of **Editor target**. The simulator indicator
shows GP25, virtual milliseconds and writes after each submission.

Select **Pico 2 (Hardware)** and click **Connect**, or enter code and
confirm the detected port. The connection line shows the port. Use
`:board` for firmware identity, protocol capabilities and board services.
The permitted I²C addresses describe monitor capabilities, not detected
peripherals. **Disconnect** ends the session and releases the port.
Studio's `:help` works offline, including before connecting.

### Expression results and faults

Enter `1.5 + 1.2` in C to see `2.7` (the Pico firmware may display
`2.70000`). A trailing semicolon executes a
statement without printing its value. An exported program uses the same
format as the prompt. Expressions with side effects run once.

Runtime errors such as **Division by zero** show the cause. Enter
`:details` for the most recent monitor fault and program counter.
Duplicate BASIC routines identify the earlier submission and line.

### Visual debugging

Open **Source** to see accepted submissions numbered as
`submission:line`. Click an executable line to set a breakpoint. A dot
marks it. Click again to clear it or choose another line to move it.
Submitting a call that reaches the breakpoint displays the paused source
line and live integer locals.

Alternatively click **Debug next**, then enter an expression. Use **Step
into** to follow calls, **Step over** to stay in the caller and **Continue**
to resume. A first stop at a function header can precede argument setup.
Step once more to see the values. The buttons preserve text being edited.
These controls operate on the Interactive session only.

### Paste and Run

Copy a block and choose **Session → Paste and Run…** with an empty prompt.
Review the language, target and numbered submissions before pressing **Run**.
Use one statement or expression per line. Multiline functions and BASIC
blocks stay together. Use ordinary Enter to submit a single cell instead.
Commands, incomplete blocks and pastes over 32 KiB or 100 submissions are
rejected. The first error or pause stops the batch. Earlier effects remain,
including GPIO changes. Continue finishes only the paused submission.

From an open document use **Expand** and **Show editor** to change the
layout. Studio remembers the expanded preference for editor sessions.
Use **Source** and **Locals** independently to reclaim horizontal space.
Opening Interactive from Welcome is always full size and keeps the
session available when you return to Welcome.

### Checking a physical board

Select Pico 2 (Hardware). **USB setup** opens the connection test and
monitor installer. **Connect** starts a RAM session and **:board** repeats
the board, processor, port, monitor version and capabilities. An older
version with CELL1 can work. A successful serial test by itself does not
guarantee CELL1. DBG1 indicates debugger support. If CELL1 is missing,
back up your board, choose **USB setup → Save monitor UF2…**, then follow
the BOOTSEL instructions in the dialog. Replacing firmware is separate
from running a submission. Disconnect before testing the port again.

### Finding commands and earlier code

Type **:help** for grouped descriptions. Type **:his** then Tab to complete
**:history** in Studio. Ambiguous prefixes list possibilities. **Ctrl+R**
or **Session → Search history** searches accepted submissions locally,
without executing them. **:history twice** does a case-insensitive search
with original submission numbers. Recall with Alt+Up also includes failed
attempts. **:load** executes source, **:export** creates a standalone
program, and Save Session stores editable submissions and drafts.

### From an experiment to a program

Finish the current block or paused call and clear unsent text. In Session:

- **Copy as runnable program** puts ordinary C or BASIC on the clipboard.
- **Open as source file** creates an unsaved Debug document with the same
  language and target. Save changes to any open project before leaving it.
- **Create project from session…** asks for a new folder and creates a
  Debug project with main.c or main.bas for the selected target.

In **Preview program**, exclude experiments and keep the default helpers
or choose **Combine statements in main**. Click OK to proceed.
Conversion never executes code. Review the resulting source before Run.
Accepted statements, including earlier device writes, run again from
the beginning. The program does not contain RAM, history commands, local
breakpoints or a serial port. For hardware disconnect the prompt before
using the project Run button. Add any local include files separately.

## Recovering a session

A compiler rejection does not change the live program. Recall it with Up.
A runtime fault can leave declarations and device writes in place. Check
`:history` and `:details`. Unfinished and faulted rows block program export.
Save Session preserves them in CVMREPL2, which requires Studio 0.1.11
or later. Clean sessions still use CVMREPL1.

Use **Session → Review and replay**. Faulted or uncertain rows start excluded.
Edit and include a row to retry, skip it to retain its source, or remove it.
Confirm only if repeating the selected rows from scratch is safe, especially
on USB. Cancel leaves the live session alone. Opening an older session stops
at the first error and retains the remaining rows for review. Replaying
without a declaration may require editing dependent rows.

### Paused arithmetic

Use live 32-bit integer locals, parameters and available globals with parentheses. C supports comparisons
(`n == 21`), logical and bitwise operators, shifts from 0 to 31, unsigned
suffixes and hex literals. BASIC supports `n = 21`, `<>`, AND, OR, XOR, NOT
and MOD. Each operation wraps to a word. Division truncates toward zero.
Try `:hex -1` for 0xFFFFFFFF. Calls, assignments, increments, pointers
and floating-point evaluation are unavailable in this read-only view.

### Interrupted pastes

Edit one submission per row before Run. C initializers may continue after
a trailing equals sign. After an error choose **Session → Recover paste**.
The first row is the failed submission. Edit it and Retry, skip it, or
Cancel to keep the queue. At a breakpoint, finish debugging first. Only
the unsubmitted tail remains after a successful pause. Previously executed
rows are never automatically rerun. Hardware execution requires confirmation.
Save Session keeps pending source inactive for later review.

### Hardware connection

Selecting Pico 2 (Hardware) leaves USB disconnected. Help, history,
declaration queries, fault details and unknown commands do not open a port.
Connect or submit `:board` to negotiate the monitor. Busy means a request
is underway. Connected identifies the selected port as of the last request.
Disconnected after a transport failure requires releasing the old session.
Monitor incompatible means the firmware lacks CELL1. Use USB setup to
obtain a compatible UF2 after backing up your board.

### Arming a stop

**Debug next** or `:debug` waits for executable input. Function definitions,
headers and explicit declarations leave it armed. Initializers still run,
including any device calls. Existing breakpoints remain independent.
Choose **Cancel debug** or enter `:debug cancel` to disarm. The status
line distinguishes compiling, executing, paused and faulted requests.
Short operations can finish before the next display refresh.

## From experiments to a program

In Session, choose Copy as runnable program, Export Program, Open as source
file or Create project. In Preview program click rows to exclude experiments.
The default keeps one helper per executable submission. **Combine statements
in main** places their bodies in C `main` or BASIC `SUB main`, retaining
file-scope variables and functions. This changes the scope of early returns
and can change macro visibility. Keep prerequisites selected. Preview does
not compile or execute code. Build before running, especially on hardware.
The CLI `:export` retains the helper form.

### Correcting a stopped paste

Save Session records a faulted submission once, followed by the inactive
tail. Confirming Retry or Skip retires the failed attempt from the program.
Its live number remains visible in `:history` as superseded. Save Transcript
to retain the original attempts. Session files and program previews contain
the revised source. Previous effects, including writes, cannot be rolled back.

### Pausing a loaded file

Use `:debug`, then `:load path` to pause in a trusted file. Like a paste,
loading stops at a breakpoint. Use `:continue` to finish that submission.
Use `:resume` to run the remaining file submissions in order. Studio asks
before resuming on USB. File contents are held in memory with original
line numbers. Save Session keeps the unexecuted tail inactive. After a compilation
error, use `:pending` to inspect rejected and unsubmitted rows.
Reset discards pending work.

### Integer literal types

The C prompt and paused inspector classify literals above 2147483647 as
unsigned, even in decimal. Thus `4294967295` displays as 4294967295 and
`2147483648 > 0` returns 1. C accepts U and L suffixes with 32-bit long.
BASIC interprets the same decimal words as signed. Run
`ctest --test-dir build -R 'repl.integer-'` to compare paused evaluation
with compiled VM output for both languages.

### Cancel input or cancel debug

While entering a block, **Cancel input** (`:cancel`) discards the submitted
draft lines. A pending debug request stays armed. **Cancel debug**
(`:debug cancel`) disarms the request and leaves the block intact. Use
both to abandon both operations. Look under More in a compact pane.

### Inspect persistent variables

Enter `DIM foo = 21` in BASIC or `int foo = 21;` in C. Enter `:debug`
and `foo * 2`. At the stop use `:locals`, `foo` or `:hex foo`. The Locals
view separates 32-bit integer locals, parameters and globals. The nearest
live name wins in expressions. Physical boards require **GWORD1** in
`:board` capabilities for global reads. With an older monitor continue
and evaluate the variable at the normal prompt. Back up the board before
replacing firmware. Desktop and simulator use the bundled monitor.

### Pasting from the clipboard

Paste into an empty, ready prompt with Ctrl+V or the platform Paste command.
When Studio detects several complete submissions, review the rows and
choose **Run separately**, **Insert original as one block** or **Cancel**.
Insert keeps the original clipboard text without running it. For a C
statement followed by a bare expression choose Run separately. Single
functions, incomplete blocks and edits inside existing text use normal
paste. Physical execution still requires confirmation.

### Connection and submission status

On a disconnected hardware target, Debug next and Cancel debug work
locally. Connect explicitly or submit code when ready to open USB.
Reset or changing targets clears an offline request. A queued request
is pending until compilation or execution starts. The status line
distinguishes completion, rejection, faults and interruption. In live
`:history`, a paused row reads **[paused]** until it finishes. Successful
rows are unmarked. Saved sessions cannot restore a running stack, so an
unfinished row remains excluded on replay.

### Recovering a loaded file after a runtime fault

If a file faults during loading or stepping, `:resume` stays blocked. Use
`:pending` to check the failed line and remaining source. Inspect the device
before proceeding. A retry can repeat writes made before the fault.

- `:retry` reruns just the failed submission. Use `:retry 6*7` to replace it.
- `:skip` retires the failed submission without running code.
- Check the result before entering `:resume` for the remaining lines.

History keeps retired attempts. Neither action rolls back VM or device state.
Compilation errors in a loaded submission also stop the file. A rejected
line has no VM number. Use `:retry 6*7` to correct it, or `:skip`, then
`:resume`. Earlier lines are never automatically replayed. Save Session
retains rejected and unsubmitted lines for later review. A missing file,
an incomplete block or a broken connection must be resolved separately.

### Keep the session and abandon a file

Choose **Session → Discard remaining submissions** or **Discard remaining**
and confirm. The command `:discard` acts immediately. Both remove unexecuted
file rows and retire any failed file attempt. A paused call remains paused.
Use Continue to finish it. Variables, earlier writes and history remain.
Save Session first to keep a copy of pending source. The separate `:cancel`
command clears unfinished keyboard input.

### Choose a prompt file in Studio

**Session → Load source file…** executes trusted prompt submissions in the
current language and target. Use **Debug source file…** to pause on the first
executable submission. After Continue, choose **Resume loaded file** for
the rest. The picker remembers the folder. Opening a saved session is a
separate operation. Check the selected target before approving USB execution.

The equivalent commands are `:load "path with spaces.txt"` and
`:debugfile "path with spaces.txt"`. Matching single or double quotes are
optional. Backslashes in Windows paths are literal.

### Fixing paused expressions

Use `:locals` to see live integer names. A misspelling may suggest a nearby
name. Calls and assignments must wait until execution continues. In C,
`foo == 21` compares values and a single trailing semicolon is optional
while inspecting a value, including with `:hex`. BASIC compares with
`foo = 21`. For an unavailable hardware global, continue and inspect it
at the normal prompt. At that prompt C expressions still omit the semicolon
when you want to display a result.

### Review pending file work

Choose **Review file…** beside the prompt or **Session → Review pending
file…**. The view lists the original file path, source line numbers and
completed, paused, failed, skipped or pending submissions. The command
`:pending` displays the same information. Studio uses the source already
loaded in memory, even if you edit the file on disk.

Use **Continue** to finish a paused call. **Resume file** runs remaining
submissions until another stop. **Repeat failed row…** previews the failed submission.
To change it, enter a command such as `:retry 6*7`. **Skip** retires the
failure without running the following line. Check earlier effects first.

On USB, review the port, source and any replacement before choosing
**Retry on hardware** or **Resume on hardware**. Cancel leaves the queue
intact. If an output is in an unexpected state, inspect it before resuming.

### Correct a failed initializer

A variable can already have storage when its initializer fails. In a loaded
file, use `:retry int answer = 42 / 2;` in C or `:retry DIM answer = 42 / 2`
in BASIC. Keep the original name and type. The retry assigns the existing
variable once. Other declarations still follow normal duplicate checks.
Check the value with `answer`, then use `:resume`. Retry does not undo
earlier writes, including any made by the failed initializer.

### Keeping recovered variables

Save Session, Review and replay, program preview and export keep the original
declaration without its failed initializer. Successful corrections follow it
in order. Keep the declaration selected when later lines use the variable.
A skipped initializer leaves fresh storage zero-initialized on replay.
Sessions save source, so changes to a live device are never rolled back.

### Edit a failed file submission

Click **Edit and retry…** beside the input or in **Session**. Check the
language, target, file, line and error above the editor. Edit one complete
submission, including any lines of a function or block. Enter adds a line.
Cancel leaves the original error and pending rows intact. Retry runs only
the edited submission after any USB confirmation. Review the result before
choosing Resume file. **Repeat failed row…** previews what bare `:retry` will execute. Confirm to
repeat that row or cancel to keep the current edit. The failed row can
differ from the loaded text after a replacement itself traps. Use
`:pending` to preview in the CLI, where `:retry` runs immediately.

### Cancelling a USB review

Cancel clears a bare `:resume` or `:retry` so the Session menu works
immediately. A replacement from the editor or a typed retry with source
remains in the prompt. Edit it and press Enter to review again, or clear
the input before using menu actions. Cancellation leaves queued rows intact.

### Reading file recovery history

Use `:history` after recovery. A **replaced** attempt has a new submission,
**skipped** means you passed over that row, and **discarded** means you
abandoned the file work. An intermediate retry that faulted again can be
**superseded**. Rejected file lines use the file name and line because
they never ran in the VM. These labels describe the live session. Save
Transcript for an audit trail. Save Session keeps active source and drafts.
When only the failed row remains, discard confirms the session is preserved.

When a correction fails, **Edit and retry…** reopens your latest text and
its diagnostic. **Restore original** copies the original file submission
back into the editor. You can still edit or cancel before running it.
A compiler rejection does not change the last executable attempt.

For an initializer that already reserved storage, use a matching declaration
or a direct assignment to the same variable. For example, use
`average = total / samples;` in C or `average = total / samples` in BASIC.
A bare result like `42` would leave the variable unchanged. The editor
keeps such a correction open. To intentionally do something else, skip the
initializer and submit the new code separately.

Studio asks before skipping an initializer that reserved storage. Skip
leaves earlier effects intact and reports the retained integer when the
monitor supports GVALUE1. On older boards, enter the variable name at the
normal prompt to inspect it. Decide whether to assign a value before
resuming. Skip never runs the next line automatically.

After a successful retry the transcript says **Correction accepted**.
For a repaired initializer it shows the integer value when readable.
Check the remaining count before choosing **Resume file** or typing
`:resume`. **File complete** means there are no more queued submissions.
If the debugger stops mid-retry, finish that call before expecting confirmation.

### Variables panel

Choose **Variables** beside Source and Locals (or under **More**) to
keep persistent names, types and values visible between submissions. Studio
remembers panel visibility. Use `:vars` for a text snapshot. Locals still
shows the current call when paused. Reading values does not add submissions
or execute expressions. Only 32-bit integer symbols with debug information
have a numeric value. A dash marks a non-variable declaration.

On USB check `:board`. GVALUE1 provides stopped values and GWORD1 provides
paused ones. **Unavailable** means no safe read was possible, never an
assumed zero. You can still evaluate a name at the normal prompt on a
CELL1 board. This runs a new submission.

A rejected file submission appears immediately in `:history` as
**rejected, pending**. Later rejected submissions are labeled **rejected,
retry** and have no VM number. Use `:history name` to find them. These
entries are part of the live transcript, excluded from executable source.
Review file and `:pending` show the latest rejected edit separately from
the failed row. Bare Retry still repeats the failed row. USB approval
shows the exact source that will run.

### Resume or replay?

**Resume file** continues the current queue. Opening a saved session
rebuilds it from the beginning. Studio preserves lines that had not run
as inactive **unsubmitted** rows. Review and replay shows counts of active,
rejected, unsubmitted and other inactive rows. **Include remaining** marks
only unsubmitted rows for execution. Correct or exclude earlier failures
separately and check dependencies. OK leads to confirmation.

USB replay names the selected port, language and submission count. Choose
No to leave the current session intact. Replaying can repeat device writes.

If **Repeat failed row…** fails again, **Edit and retry…** still opens
your last explicit edit with its diagnostic. The failed execution and
the originally loaded source remain separately visible in `:pending`.

If a restored session has inactive rows, choose **Review and replay…**
above the input. Check which rows say **Run** before confirming. Replay
starts at the beginning and can repeat device writes. The command
`:resume` only continues a live file queue.

### Saving a correction in progress

On small displays, resize **Review and replay** or use its vertical scroll
bar to reach the editor. **OK** and **Cancel** stay outside the scrolling area.

Opening a saved session and confirming its rows unchanged does not require
another save after a successful replay. Editing, removing or changing which
rows run will prompt you to save before switching targets or closing.

After an unsuccessful retry, Save Session preserves the editable source,
its diagnostic and the originally loaded text. Changing targets or closing
Studio checks for unsaved corrections. Open the saved session and select
**correction draft** in Review and replay. Edit or restore the original,
then use **Skip / Include** to opt in. Include remaining never activates a
correction draft. While reviewing, including and excluding a correction
keeps its diagnostic and **Restore original** available. Removing the row
deletes that draft from the proposed replay. Files with these drafts use CVMREPL3. Older formats still
open, and sessions without correction metadata retain the earlier formats.

If a compiler error prevents a recognizable variable declaration from
running, keep the intended name in the replacement declaration. For example,
repair `int average = total / sampls;` by correcting the spelling of
`samples`. A bare result or a different name would leave later rows
without `average`. To abandon the declaration choose Skip explicitly.

### Arranging the inspector

Drag the horizontal dividers between Source, Locals and Variables to
allocate more space to a view. Studio remembers the proportions separately
for each combination of visible panels. Locals scrolls independently.
When Source is visible its pane reserves room for the execution line.
Use Expand in a small project window to give Interactive more space.

### Functions and call state

**Functions** lists C signatures and BASIC FUNCTION and SUB headers.
**Variables** contains persistent data. **Locals** shows the parameters
and locals of the paused call. Use `:locals` for the full text report
including globals, or `:vars` for all persistent declarations. Buttons
that do not fit the toolbar are available under More.

On a physical Pico 2 the Variables pane offers **Firmware help…** when
the monitor lacks the read capability needed now. GWORD1 is used while
paused and GVALUE1 between submissions. Continue and enter the variable
name at the prompt to read it on an older compatible monitor. Opening
help does not change the board. An unavailable value does not mean zero.

Resize Variables columns by dragging their header boundaries. Scroll
horizontally for wide columns or hold the pointer over a cell for its
full text. Right-click a row (Control-click on macOS) to copy its name,
type or displayed value. These actions never submit a VM expression.

### Loading the same file again

Before loading or debugging a file, Studio and the command line reject
repeated prompt declarations within it. The error identifies both lines.
Correct the file and load it again. No earlier rows have run. This check
covers recognized variables and routines, with BASIC names matched without
regard to case. It does not predict every compiler or runtime error.

Names persist until reset. Studio checks recognizable C and BASIC
declarations against the current session before running a loaded file.
**Start fresh and load** offers to save changed work first. **Load into
current session** keeps existing names and can execute earlier lines
before a conflict stops the file. **Cancel** leaves everything in place.
Assignments to existing names are allowed. The check also covers Debug
source file. Physical loads still require USB approval.

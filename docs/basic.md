# CVM BASIC

## First desktop program

Choose **File → New BASIC file**, enter the following and press F5.

```basic
PRINT "Hello, world!"
```

### Debug a desktop function

Choose Project → New project. Pick an unused name, Desktop VM, Debug,
BASIC and Multi-file application. Click Create and press F5. Expect 42
in Console. Open twice.bas and click in the gutter
beside RETURN. Press F6 to pause in main.bas. Continue runs to RETURN
on line 2 of twice.bas. Alternatively, Step into (F11) at the call pauses
on the FUNCTION declaration on line 1 first. Continue from there to reach
the RETURN breakpoint. The parameter n should be 21.
Choose Step over (F10) once to return to main.bas. Select Console and
choose Step over again to print 42. After a successful exit, Project →
New project closes the completed session for you. Use Help → CVM BASIC
to return to this reference offline.

![The desktop debugger stops inside twice.bas with n equal to 21](images/studio-basic-desktop.png)

Choose Edit after completion. Change 21 to 7 in main.bas, save and run
again to print 14. If the breakpoint is skipped, use Debug instead of Run
and check that the marker is beside RETURN in twice.bas.

### Read input

To test console input, Run the next example and enter 77 when prompted.
Expect 25 degrees Celsius. You can also preload 77 in Program input.

```basic
DIM temperature AS DOUBLE
INPUT "Fahrenheit? "; temperature
PRINT "Celsius = "; (temperature - 32) * 5 / 9
```

## First embedded program

Choose Project → New project and enter an unused name. Select Pico 2
(Simulator), Debug, BASIC and Blink LED. Both C and BASIC offer Blink LED.
Look for **BASIC** and **blink.bas** in the preview heading. If you see
blink.c, change Language to BASIC before clicking Create. This exercise
requires no board. If asked for a port, check the target.
For visible flashes, check **Real-time delays (Run)** in the simulator
panel before pressing F5. With the default fast clock the LED may already
be off when you look. In either mode, Console shows two pairs of LED on
and LED off. The delay setting only affects Run.

Set a breakpoint on DELAY_MS,
start debugging and continue. The first two stops show edge equal to 1
and 2. With Console open, check Hits in the status bar alongside the
source line. Continue to see 3 (on), 4 (off) and then exit. Restart
resets the displayed count for another pass. Choose Edit.
In blink.bas change DELAY_MS 250 to DELAY_MS 500. Save and run with
real-time delays enabled. The same two flashes now take about two seconds.

```basic
FOR edge = 1 TO 4
    IF GPIO_TOGGLE(LED_GREEN) THEN
        PRINT "LED on"
    ELSE
        PRINT "LED off"
    END IF
    DELAY_MS 250
NEXT edge
```

![The simulator shows the LED on at the first DELAY_MS stop](images/studio-basic-blink.png)

### Optional hardware

Stop before switching to Pico 2 (Hardware). Use Help → Connect
your Pico 2 to test the resident monitor first. F5 runs in RAM.
Build → Install application writes flash after confirmation. Review the
application name, free slots and automatic startup before accepting.

On the board, connect a USB data cable and choose the monitor port when
prompted. Keep the same breakpoint and press F6, then Continue twice.
Verify edge changes from 1 to 2 in Locals. If the port is busy, close
the device monitor or any serial terminal. Stop releases the port.
If the board lacks the resident monitor, see [Pico 2 setup](pico2.md).

Compile a .bas file with cvmcc and link the guest library for console output.
Run the resulting image with cvm or step through it with cvmdbg.

```sh
bin/cvmcc -g examples/basic/main.bas examples/basic/shift.c -lguest -o build/mixed.cvm
bin/cvm build/mixed.cvm
```

The mixed example prints 42. Names fold to lowercase. Use one statement per
line and an apostrophe or REM for a comment. Diagnostics give the path,
line and column. The compiler has private scanner, symbol, IR emitter,
expression and statement modules in a single ANSI C translation unit.

## Optimizing BASIC

Use `bin/cvmcc -O2 program.bas -lguest -o build/program.cvm` for a release
build. The driver defaults to -O2 without debug information. Invoking
cvmbasic directly defaults to -O1. Specify the level when comparing builds.

- **-O0** keeps frame storage and skips the shared optimizer.
- **-O1** simplifies instructions and reuses temporary registers. Use
  `-g` or `-g -O1` for source debugging with stable frame locations.
- **-O2** also keeps integer parameters and eligible local integers in VM
  registers. First assignments inside a conditional or loop body stay in
  the frame. Arrays retain index checks. Global variables stay in memory.

A FOR without STEP gets a shorter loop at -O2. It still captures the
limit once, skips an empty range and increments the counter after the
last iteration. Even at 2147483647 the final increment wraps and exits.
An explicit STEP keeps the general signed-step code, including zero and
negative steps. Both CVM1 and CVM2 support promotion. CVM2 also uses its
direct zero branch.

For compact CVM2 at -O2, the linker resolves named routine targets
directly in the call instruction. CALL1 passes one argument from its VM
register. CALLD handles zero or multiple arguments. Nested arguments
finish evaluating before the outer call stages its arguments. This
applies to FUNCTION, SUB and guest library calls. Debug builds, -O1
and CVM1 retain the original calling sequence. Recursion still consumes
a frame per call. These changes require no new monitor instructions.

See the [language comparison](benchmarks.md#comparing-with-python) for
runnable examples and measurements.

## Integers

Use DIM n AS INTEGER (initially zero), CONST limit = 10 and n = n + 1.
LET is optional. OPTION EXPLICIT before functions requires declarations.
Signed 32-bit integer arithmetic includes MOD and truncating division.
Comparisons =, <>, <, <=, >, >= return 0 or 1. NOT, AND, XOR and OR
use zero for false and evaluate both operands.

## Decisions

Write IF condition THEN, zero or more ELSEIF condition THEN clauses,
an optional ELSE and END IF on separate lines. SELECT CASE expression
evaluates once. Each CASE expression tests equality. CASE ELSE is the
optional default before END SELECT. No case falls through.

## Loops

FOR i = 1 TO 4 STEP 1 includes both endpoints. NEXT i increments the
counter. A negative STEP counts down. A zero step skips the body.
WHILE condition ends with WEND or END WHILE. DO and LOOP accept WHILE
or UNTIL tests at either end. EXIT leaves the nearest loop and CONTINUE
advances to its increment or next test.

## Programs and routines

Statements before the first routine form an implicit main returning zero.
Alternatively use FUNCTION main() with a final RETURN expression and END
FUNCTION. SUB display(n) ends with END SUB and is invoked by CALL display(7).
Pass words by value. Same-file calls must agree on argument count.
GLOBAL total before executable code creates a zeroed file-wide integer.

## Text

PRINT "Hello, world!" is a complete program. Double quotes inside a
literal are doubled. Use DIM name AS STRING or name$ for text.
Strings hold 255 bytes plus a zero terminator. Concatenation with + truncates
to that capacity. PRINT separates items with semicolons (adjacent) or
commas (tabs). A trailing separator suppresses the newline. Link -lguest.

## Arrays

DIM a(2,3) AS INTEGER allocates three rows of four zeroed words in
the current frame. The upper bound is inclusive. Use a(1,2) = 42 and
PRINT a(1,2). Up to four dimensions and 32768 elements are accepted.
Each access checks all indices. A violation stops the guest. With compact
CVM2 and -O2, one unsigned branch per dimension rejects negative and
out-of-range indices before the next expression runs. Valid accesses
avoid guest calls. A shared failure block invokes the guest bounds
diagnostic, so keep linking -lguest. Debug builds, -O1 and legacy CVM1
objects retain the per-dimension helper calls.

## Numbers

Use AS DOUBLE and literals like 1.5 for binary64 on a floating-enabled
SDK. Use AS FIXED and 1.5! for Q16.16 on integer targets. Link -lfixed
for fixed operations. Integer operands promote to the other numeric type.
CINT, CFIX and CDBL convert integers and each numeric family. Converting
between fixed and double requires an explicit integer intermediate, losing
fractional bits. Fixed output has four decimal places. Use explicit
comparisons for floating conditions. Keep routine parameters and returns
integer words. A double temporary belongs to its current function.

## String functions

LEN(s) counts bytes. LEFT$(s,n) and RIGHT$(s,n) take up to n bytes.
MID$(s,start,n) starts at position one and defaults to the remaining text
when n is omitted. INSTR(s,part) returns a one-based position or zero.
STR$(integer) produces decimal text and VAL(text) parses a signed integer.

## Desktop runtime

INPUT "Number? "; n reads one line. Declare the destination first for
DOUBLE, FIXED or STRING. ABS and RAND work on integers. SQRT, SIN, COS,
LOG and EXP require -lm and floating support.

FILEOPEN(1,"notes.txt","w"), WRITELINE(1,"hello") and FILECLOSE(1)
return 1 on success, 0 on failure. Read with mode "r", READLINE$(1)
and EOF(1). Slots are numbered 1 through 13. Lines retain up to 255 bytes.
File access defaults off. Use --files or Studio's Allow host file access
only for trusted programs. This grants the user's file permissions.

## Board functions

Use CVM2 and select the board in Studio or the simulator on the CLI.
GPIO_TOGGLE(LED_GREEN), GPIO_GET(LED_USER), GPIO_SET mask, GPIO_CLEAR mask,
GPIO_READ(), MILLIS(), DELAY_MS 250, HAL_VERSION() and HAL_AVAILABLE(service,
device) use the same capabilities as C. BUTTON_USER identifies the user
button where present. Printing a single string line needs no guest archive.

```sh
bin/cvmcc -g examples/basic/blink.bas -o build/blink.cvm
bin/cvm --target sim-pico2 build/blink.cvm
```

## Devices

I2C_READ(address,register), I2C_WRITE address,register,byte,
UART_WRITE byte and SPI_TRANSFER(byte) require the corresponding HAL
services. Availability varies by board. Link -lperipherals -lguest for
TMP102_READ() (signed sixteenths of a degree Celsius, 32768 on failure),
OLED_INIT(61) and OLED_PAGE(page,column,bytes). OLED operations return zero
on success. The panel accepts up to 128 nonzero pixel bytes per page.
This is raw pixel data. No text rendering is implied.

## Pico 2 checks

Studio applies --basic-pico2 on Pico 2 BASIC projects. This rejects
a single function exceeding 2048 registers or consuming the entire
131072-byte guest RAM. It cannot predict recursion, total data or combined
call depth. Exercise the image with realistic limits before deployment.

```sh
bin/cvm --target sim-pico2 --ram 131072 --registers 2048 --frames 256 build/blink.cvm
bin/cvmctl --port /dev/ttyACM1 try build/blink.cvm
```

Replace the example port with your board's port. The try command runs
in RAM and leaves installed applications alone. Expect LED on, LED off,
LED on, LED off and result zero.

## Debugging

Build with -g. In Studio set a breakpoint after an assignment, press F6,
then Continue. Locals shows strings, fixed-point values, doubles and arrays.
Use the Watches panel to inspect an element such as grid(1,2), or enter
print grid(1,2) in the debugger. BASIC source frames accept case-insensitive
names, optional dollar suffixes, =, <>, MOD, AND, OR, XOR and NOT.
Watch writes with watch grid(1,2). The inspector evaluates integer
expressions and decimal arithmetic. Inspect strings by name. It does not call
guest functions. String previews are bounded and replace control bytes.
When stepping into a C source file the C expression rules apply.

## Limits and compatibility

Use one statement per line, up to 4095 bytes and 63 characters per
identifier. Each routine has up to 128 bindings and calls accept up to
128 arguments. Expressions and blocks nest up to 64 levels. Each file
supports up to 256 routine names and 512 emitted text literals including
format strings. Use integer arguments and results at routine boundaries.
Declare variables before branches that might skip their first assignment.
Arrays and GLOBAL declarations hold integers. Use an explicit type for
noninteger INPUT. This dialect has no line numbers, GOTO, heap strings,
dynamic arrays, objects or garbage collector.

Studio chooses standard archives when the project leaves libraries at
their defaults. If overriding the list, include peripherals for the board
drivers, fixed for Q16.16, m for math functions and guest for runtime
helpers. Use the matching SDK for the compiler, runtime and debugger.

## Verification from source

Build the full suite with testing enabled. Run
`ctest --test-dir build -L basic --output-on-failure` and
`bin/cvmstudio --self-test` on a graphical desktop. The latter builds
temporary copies of the desktop, mixed-language and Blink examples.

### Project linker settings

Project Settings → Linker shows the effective archive list even with defaults
enabled. Adding a library starts from that list. Use HAL fixed point replaces
fixed in place. Enable defaults to return to automatic selection.

### Editing

Edit → Toggle comment adds or removes an apostrophe on each selected
nonblank line. Return aligns closing statements to their opening block.
CASE aligns one level inside SELECT CASE. C files retain C comment and
brace handling in mixed projects.

### Finding names

F12 on TWICE navigates to FUNCTION twice(n), even before the next
background check. Find references ignores comments and quoted text.
Press Ctrl+Space to complete project names and keywords. Choose Show
signature on a routine name or just after the opening parenthesis
of an intrinsic such as MID$( to see its parameters.

### Problems and corrections

The compiler resumes at the next statement after a syntax error, reports
up to 20 errors and never emits a partial object. Fix the earliest problem
first. Missing block terminators name the opening line. Misspelled local
names can suggest a nearby declaration. BASIC calls across files are
checked at link time, including Release builds. Double-click a Problems
row to return to the call. Rebuild old objects with the current SDK for
these checks. C and legacy definitions retain their existing ABI checks.

### Interactive desktop input

Desktop BASIC starts with **Interactive input (Run and Debug)** enabled. Leave
the preloaded input empty, Run or continue from a breakpoint, then type in
the Console entry and press Enter. During debugging, the entry switches from
commands to program input when requested. Use at most 255 bytes per debug
line. Send EOF to end the stream. For repeatable tests put one answer per
line in the desktop input panel. This takes priority over interactive input.
A numeric INPUT rejects malformed answers. Exhausting input reports an error
so a missing answer can be distinguished from a genuine zero.

### Inspecting a running program

With Debug selected, set a breakpoint on FOR and Continue. The breakpoint
uses the repeated loop test, including the final test for termination.
Step over skips the unused ELSE arm. At completion the execution marker clears.
Locals list array extents (element counts), and long strings show an
ellipsis. Watch an element with `samples(1)`. Decimal watch arithmetic
such as `temp * 1.8 + 32` and comparisons use host double precision for
FIXED and DOUBLE values. These are inspection calculations, so they do
not simulate fixed-point rounding or saturation. If a watch is unavailable,
check that the variable is in scope, the index is valid, the operation
supports the type and the divisor is nonzero.

### Simulating a temperature sensor

Create a BASIC project for Pico 2 (Simulator) and select **TMP102 thermometer**.
Run prints `Temperature: 23.0000 C`. For an existing project open Project
settings → Hardware → Detect devices from C includes and BASIC calls.
Review the TMP102 and SSD1306 selections, the OLED address and the Linker
libraries, then save. Detection reads unsaved edits and ignores BASIC
comments and quoted strings. Missing simulated models generate Build
warnings so you can still exercise the disconnected case.

TMP102_AVAILABLE() attempts a fresh sample and returns 1 for success.
TMP102_READ() returns signed sixteenths. TMP102_CELSIUS() returns DOUBLE
and requires floating support. Each read is independent. Check either
reading against TMP102_ERROR (32768) before conversion. Compare OLED
status against CVM_I2C_OK, CVM_I2C_UNAVAILABLE, CVM_I2C_ABSENT,
CVM_I2C_REJECTED, CVM_I2C_TIMEOUT or CVM_I2C_RANGE. On hardware the
corresponding physical device must be connected.

## Working through the examples

Choose **File → Open examples → BASIC** and pick a working directory.
Edits belong to your copy. Stop debugging before switching examples.

- **basic-input** converts minutes to seconds. Run, enter 2 and check
  for 120 seconds. In Debug place a breakpoint on PRINT, Continue,
  enter 2 in Console and inspect minutes. Change the preloaded answer
  to 3 and rerun to get 180.
- **basic-files** tries to read the first line of the project manifest.
  First Run reports denied access. Review the source, enable **Allow host
  file access** for this trusted copy, confirm and rerun. Expect an
  opening brace. The permission covers files accessible to your account.
  Turn it off again after the test.
- **basic-desktop** computes the sum of five squares. Step through the
  loop and compare the running sum with the final result of 55.
- **basic** calls C from BASIC and BASIC from C. In main.bas, Step into
  shift(19). The C declaration for twice accepts and returns int.
  Step into twice(1), then return to shift.c. The C result is 21 and
  the outer twice returns 42. Use lowercase external names, matching
  argument counts and 32-bit integers. Include both files in the project
  and define main exactly once.
- **basic-blink** and **basic-temperature** run on Pico 2 (Simulator).
  Blink only needs the onboard LED for hardware use. The thermometer
  needs a TMP102 at address 0x48 if you switch to hardware.

### Finding and fixing a mistake

In the multi-file template, place the cursor on twice and press F12.
Use Find references to see the call. Change the call to twice(21, 2)
and Build. Open the argument-count diagnostic to return to the call,
remove the extra argument and rebuild. Fix errors from the top down.
Recovery continues on later lines and an earlier error can produce
secondary messages. A failed build cannot run a stale image.

## Alphabetical built-in function reference

Parentheses show arguments. A dollar suffix denotes a string result.
Use INPUT and PRINT as statements. Device commands also accept statement
syntax. Optional parameters are enclosed in square brackets.

| Call | Result or effect |
| --- | --- |
| ABS(n) | Integer magnitude |
| CDBL(n) | Convert to DOUBLE |
| CFIX(n) | Convert to Q16.16 |
| CINT(n) | Convert to INTEGER |
| COS(x) | Cosine in radians |
| DELAY_MS(ms) | Advance board time or wait |
| EOF(slot) | True at end, error or invalid slot |
| EXP(x) | Exponential |
| FILECLOSE(slot) | Close a stream, 1 on success |
| FILEOPEN(slot,path,mode) | Open a stream, 1 on success |
| GPIO_CLEAR(mask) | Clear output bits |
| GPIO_GET(mask) | Query selected GPIO bits |
| GPIO_READ() | Read board GPIO |
| GPIO_SET(mask) | Set output bits |
| GPIO_TOGGLE(mask) | Toggle output bits |
| HAL_AVAILABLE(service,device) | Query a HAL capability |
| HAL_VERSION() | Board interface version |
| I2C_READ(address,reg) | Read a register |
| I2C_WRITE(address,reg,byte) | Write a register |
| INSTR(text,part) | One-based position or zero |
| LEFT$(text,n) | First n bytes |
| LEN(text) | Byte count |
| LOG(x) | Natural logarithm |
| MID$(text,start[,n]) | Slice from one-based start |
| MILLIS() | Board clock in milliseconds |
| OLED_INIT(address) | Initialize display and return status |
| OLED_PAGE(page,column,bytes) | Send raw pixels and return status |
| GFX_BEGIN through GFX_SHOW | [Buffered text, shapes and bitmaps](graphics.md) |
| RAND() | Pseudorandom integer |
| READLINE$(slot) | Read a bounded line |
| RIGHT$(text,n) | Last n bytes |
| SIN(x) | Sine in radians |
| SPI_TRANSFER(byte) | Exchange a byte |
| SQRT(x) | Square root |
| STR$(n) | Integer as decimal text |
| TMP102_AVAILABLE() | Probe with a sample |
| TMP102_CELSIUS() | DOUBLE degrees or TMP102_ERROR |
| TMP102_READ() | Signed sixteenths or TMP102_ERROR |
| UART_WRITE(byte) | Send a byte |
| VAL(text) | Parse a signed decimal integer |
| WRITELINE(slot,text) | Write a line, 1 on success |

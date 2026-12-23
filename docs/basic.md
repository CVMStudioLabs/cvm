# CVM BASIC

Compile a .bas file with cvmcc and link the guest library for console output.
Run the resulting image with cvm or step through it with cvmdbg.

    bin/cvmcc -g examples/basic/main.bas examples/basic/shift.c -lguest -o build/mixed.cvm
    bin/cvm build/mixed.cvm

The mixed example prints 42. Names fold to lowercase. Use one statement per
line and an apostrophe or REM for a comment. Diagnostics give the path,
line and column. The compiler has private scanner, symbol, IR emitter,
expression and statement modules in a single ANSI C translation unit.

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
Each access checks all indices. A violation stops the guest.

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

    bin/cvmcc -g examples/basic/blink.bas -o build/blink.cvm
    bin/cvm --target sim-pico2 build/blink.cvm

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

    bin/cvm --target sim-pico2 --ram 131072 --registers 2048 --frames 256 build/blink.cvm
    bin/cvmctl --port /dev/ttyACM1 try build/blink.cvm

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
expressions only. Inspect other scalar types by name. It does not call
guest functions. String previews are bounded and replace control bytes.
When stepping into a C source file the C expression rules apply.

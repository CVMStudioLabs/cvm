# SSD1306 graphics in C and BASIC

Draw on a 128 × 64 monochrome canvas, then call `gfx_show()` to send the
changes to the display. C and BASIC use one implementation in
`libperipherals.cva`. The Pico 2 simulator models the SSD1306 at the I²C
level, so the guest executes the same drawing and transfer code on a
simulated or physical display. An existing CVM monitor with I²C0 and
buffered writes can run these examples without a firmware update.

Open **Help → OLED graphics** offline. Place the editor cursor inside a
drawing function name such as `gfx_line` or `GFX_TEXT` and press **F1**
to jump to its entry in the table below.

## Try it in Studio

1. Launch the installed Studio. Choose **Browse examples**
   on Welcome. Open **Displays → OLED graphics in C** or
   **BASIC → OLED graphics in BASIC**. Studio creates a working copy on
   first use and reopens it on later visits. Use **File → Open examples**
   to switch examples while editing.
2. Keep **Pico 2 (Simulator)** selected and press **Run**. Look for a
   framed CVM STUDIO heading, circle, trace and a heart cut out of a
   bright rectangle. **OLED sample readings in C** and **OLED sample
   readings in BASIC** show how to format two numbers. These use constants
   and do not sample a sensor.
3. To debug, stop just before the show call. The changes are still in the
   guest's canvas. Step over the call to send the changed pages.
4. In an existing Pico project, use **Project settings → Hardware → Detect
   devices** and check SSD1306 and the address. Check **Linker** for
   `peripherals`. The C sample readout also uses `guest` for formatted
   output. BASIC Pico project defaults already include both libraries.

The examples use the [SparkFun 1.3-inch OLED](https://www.sparkfun.com/sparkfun-qwiic-oled-1-3in-128x64.html)
at its default seven-bit address of 0x3D (61). For 0x3C (60), choose **Project settings → Hardware → OLED address → 0x3c** and save.
Both languages use `CVM_OLED_ADDRESS`. Existing working copies with literal
addresses still need to replace the number in the begin call with that name.
Without project settings the default is 60. Pass `-DCVM_OLED_ADDRESS=61`
to cvmcc to override it in C or BASIC.

## A first frame

Include `<displays/graphics.h>` in C. Return values use the I²C status
codes from `<cvm_devices.h>`. Check both initialization and transfer.

Link `peripherals` and `guest` for these examples. Pass a single result to
`gfx_error(status)` or `GFX_ERROR(status)`. The function returns a string
without performing I/O. Preserve the original exit status.

```c
#include <displays/graphics.h>
#include <stdio.h>
int main(void) {
  int status = gfx_begin(CVM_OLED_ADDRESS);
  if (!status)
    status = gfx_text(5, 25, "CVM STUDIO", 2, GFX_ON);
  if (!status)
    status = gfx_show();
  if (status)
    puts(gfx_error(status));
  return status;
}
```

```basic
FUNCTION main()
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status = 0 THEN
        status = GFX_TEXT(5, 25, "CVM STUDIO", 2, GFX_ON)
    END IF
    IF status = 0 THEN
        status = GFX_SHOW()
    END IF
    IF status <> 0 THEN
        PRINT GFX_ERROR(status)
    END IF
    RETURN status
END FUNCTION
```

## Drawing reference

The origin is at the top left. Positive X goes right and positive Y goes
down. Visible coordinates run from (0,0) to (127,63). Use `GFX_ON` (1)
for light and `GFX_OFF` (0) to erase. BASIC names are case insensitive.
All parameters are integers except the two string arguments below.

| Call | Effect |
| --- | --- |
| `gfx_error(status)` | Return a read-only description or Unknown OLED status. |
| `gfx_begin(address)` | Initialize and blank the panel and canvas, select the regular font. |
| `gfx_clear()` | Erase the canvas, preserving the font. Call show to update the panel. |
| `gfx_show()` | Send only changed eight-row pages. A clean frame requires no writes. |
| `gfx_pixel(x,y,color)` | Set or erase one dot. |
| `gfx_line(x,y,x2,y2,color)` | Draw an integer line including both endpoints. |
| `gfx_rect(x,y,w,h,color)` | Outline a rectangle of width w and height h in pixels. |
| `gfx_fill_rect(x,y,w,h,color)` | Paint the full rectangle. |
| `gfx_circle(x,y,r,color)` | Outline a circle of radius r around (x,y). |
| `gfx_fill_circle(x,y,r,color)` | Paint a solid disk. Radius zero gives one pixel. |
| `gfx_font(font)` | Select `GFX_REGULAR` (0) or `GFX_SMALL` (1). |
| `gfx_text(x,y,text,scale,color)` | Draw a string from its top left at 1–8 times normal size. |
| `gfx_bitmap(x,y,w,h,hex,color)` | Draw the set bits of a hexadecimal string. |

Both text and bitmaps leave background pixels untouched. Clear the previous
field with a filled rectangle before replacing a long number with a shorter
one. Draw a bright rectangle and use `GFX_OFF` to make reversed lettering.

The regular font covers printable ASCII, 5 × 7 dots on a 6 × 8 grid. The
small font uses 3 × 5 dots on a 4 × 6 grid. It folds lowercase to uppercase
and includes digits, space, period, minus, colon, plus, exclamation point
and question mark. Unsupported bytes render as question marks. A newline
advances one scaled row and returns to the original X. Long lines clip
without wrapping. Strings end at the first zero byte.

For a bitmap, encode each horizontal row from left to right, most significant
bit first, with two hex digits per byte. Pad each row on the right to a
whole byte. Concatenate rows from top to bottom without spaces or prefixes.
An 8 × 8 heart is `"0066FFFF7E3C1800"`. A 9-pixel row needs four digits.
Both cases of hexadecimal letters work. Invalid strings leave the canvas
unchanged. Language input and string length limits still apply. Split large
artwork into horizontal strips if necessary.

## Limits and errors

The guest owns one display and one 1,024-byte framebuffer. State also
includes a page mask, a font selection and a ready flag. The two glyph
tables contain 604 bytes. No heap, floating point or native drawing
extension is required. Do not interleave raw OLED writes with buffered
drawing. Raw writes bypass the canvas. Reinitialize and redraw to resync.

Coordinates in −1024 through 1024 are clipped to the screen. Valid rectangle
dimensions are 1–1024, radii 0–128, and bitmap dimensions 1–128 by 1–64.
These bounds keep work finite even for off-screen shapes.

- Zero means success. A wholly clipped shape also succeeds.
- `CVM_I2C_RANGE` indicates invalid arguments. Use a supported address,
  color, geometry, font, scale or hex string.
- `CVM_I2C_UNAVAILABLE` is returned for drawing before successful
  initialization. A failed begin invalidates the previous session.
- Begin and show propagate driver errors such as `CVM_I2C_ABSENT` or
  `CVM_I2C_TIMEOUT`. An interrupted show may have updated some rows.
  Retry show to send the failed and remaining changed pages. After a
  power loss, initialize and redraw the entire frame.

## Command line and hardware

From the built repository root on Linux or macOS, run these commands.
The two PBM images should be identical.

```sh
bin/cvmcc -DCVM_OLED_ADDRESS=61 examples/simulation/graphics.c -lperipherals -o build/art.cvm
bin/cvmcc -DCVM_OLED_ADDRESS=61 examples/simulation/graphics.bas -lperipherals -o build/basic-art.cvm
bin/cvm --target sim-pico2 --ssd1306=0x3d --capture build/art.pbm build/art.cvm
bin/cvm --target sim-pico2 --ssd1306=0x3d --capture build/basic-art.pbm build/basic-art.cvm
cmp build/art.pbm build/basic-art.pbm
ctest --test-dir build -L graphics --output-on-failure
```

For the sample readouts, compile [readout.c](../examples/simulation/readout.c)
or [readout.bas](../examples/simulation/readout.bas) with
`-lperipherals -lguest`. See also [graphics.c](../examples/simulation/graphics.c)
and [graphics.bas](../examples/simulation/graphics.bas).

On a non-wireless Pico 2, disconnect power before wiring. With the component
side up and USB at the top, pin 1 is upper left. Connect SDA to GP4 (pin 6),
SCL to GP5 (pin 7), GND to pin 8 and 3V3 to 3V3(OUT) (pin 36).
Use the [monitor setup and USB guide](pico2.md). Select **Pico 2 (Hardware)**
and Run, or close Studio and run the following with your board's serial port.

```sh
bin/cvmctl --port /dev/ttyACM0 devices
bin/cvmctl --port /dev/ttyACM0 try build/art.cvm
```

This runs in RAM and leaves installed applications intact. Check the
actual pixels as well as the status. A successful write alone cannot
verify orientation or brightness.

## Interactive experiments

In **Interactive**, select the target and submit each line separately.
Use 60 for the Interactive simulator's default OLED. On hardware use the
actual address (61 for the unmodified SparkFun board) and connect over USB.
Use a project Run for Studio's visual simulator panel. Interactive reports
the status of each expression.

```c
#include <displays/graphics.h>
gfx_begin(60)
gfx_text(5,25,"CVM STUDIO",2,GFX_ON)
gfx_show()
```

```basic
GFX_BEGIN(60)
GFX_TEXT(5,25,"CVM STUDIO",2,GFX_ON)
GFX_SHOW()
```

Each result should be zero. The canvas persists across submissions within
a session. Reset or changing language or target starts a new session.

## Diagnose an example failure

The drawing and sample readout projects leave the Console empty on success.
For initialization or transfer failures they print the failing stage and return
the I²C status, including 2 when no display answers. Check the address first.
Disconnect power before checking SDA, SCL and supply wiring. Drawing calls
return zero on success and positive errors otherwise. The examples sum
these results, skip the transfer on error and return 5. Check text scale
(1–8), dimensions, colors and bitmap length before retrying.

## Start a new drawing

Choose **Project → New project**, an unused name, **Pico 2 (Simulator)**
or **Pico 2 (Hardware)**, then C or BASIC. Choose a template.

- **OLED graphics** draws the title, trace and heart.
- **OLED numeric readout** formats two constants. It needs no sensor.
- **Blank graphics application** clears the panel. Uncomment the example
  pixel line to light the center pixel and then add your own shapes.

All three select an SSD1306 at 0x3D and include the needed libraries.
The C **OLED display** starter remains available for low-level page writes.

## Inspect and export the simulated display

The simulator panel shows the configured address and 128 × 64 dimensions.
**No frame** means the controller has not received pixel data. **Blank**
means the display received data but has no visible lit pixels, as after
initialization. **Frame** means at least one visible pixel is lit.

Click **Expand OLED…** for a separate live window. Choose 1× through 8×
magnification and resize or scroll to see the whole display. **Save PNG…**
saves the displayed frame at its native 128 × 64 resolution regardless of
zoom. A frame must be available. Escape closes the preview. Switching to
hardware closes it as the simulator cannot see the physical panel.

## Inspect a drawing before transfer

Build with **Debug** and set a breakpoint on the call to `gfx_show()`
or `GFX_SHOW()`. Start debugging and continue to that breakpoint.
Choose **Debug → Inspect framebuffer…**. The canvas is guest RAM as of
the last debugger stop. It works with both the simulator and the USB
source debugger. There is no readback from the physical OLED.

The example shows eight dirty pages before the first transfer. Each page
covers eight rows. Step over the call. A successful update clears those
flags. On a failed transfer the remaining pages are still dirty. The
inspector uses the same zoom and native PNG export as the simulator.
Before successful initialization, or when debugging an older binary without
the canvas symbols, inspection is unavailable. Rebuild with the new SDK.

### Unsent changes on exit

Studio warns when a successful program leaves dirty canvas pages. Finish drawing
with `gfx_show()` in C or `GFX_SHOW()` in BASIC and check the result. Sending an
intentionally blank frame is valid. This warning does not change the exit code
or verify the physical display. Debug uses the final guest snapshot. For Run,
Studio requests `--check-frame` on temporary OLED builds, which checks normal
returns from main. Direct exit and custom startup code including exit handlers
can bypass this check. Ordinary builds and installed images omit the wrapper.

### Compare a frame while paused

Open **Inspect framebuffer…** before show. The left image is guest memory.
The right image is the simulator's last OLED frame. Cyan marks pixels that
would turn on and orange marks those that would turn off. After a successful
show, expect zero differences. Dirty page numbers run from 0 to 7 (eight
rows each). A rewritten page can be dirty even if all pixels match.

Point at either image for coordinates and pixel values. Choose Fit or an
integer zoom. Save PNG exports the original 128 × 64 monochrome guest image
without highlighting. Over USB only guest memory is visible. Confirm the
physical OLED visually.

### Discover calls in the editor

Type `gfx_` in C or `GFX_` in BASIC and press Ctrl+Space for names.
While typing a call, brackets in the tip mark the current argument. Escape
dismisses the tip. **Show signature** also displays the SDK description.
Press F1 on a function for the manual. These hints use nearby source text
and do not validate types or expand macros.

### Explore seven-frame animations

Choose **File → Open examples**, then **Displays** for C or **BASIC** for
BASIC. Each pair draws the same pixels and requests a 250 ms delay per frame.

| Example | What to look for |
| --- | --- |
| OLED moving bars | Ten levels scroll left using a repeating pattern. |
| OLED analog gauge | Integer offsets move the needle from 0 to 60. |
| OLED climate dashboard | Synthetic values rise from 20 to 26 C and fall from 60 to 48 percent RH. No sensor is read. |

Simulator Run can finish before you see the intermediate frames. For each
frame, break on the show call, inspect the canvas, then Step over and Continue.
On hardware, use Run to watch the changes in real time. The shipped examples
default to 0x3D. Select your address before running them.

The optional hardware test requires a built SDK, an idle monitor and a wired
display. Close Studio first. Supply your own port and address. For example,
from the repository root on Linux run

```sh
python3 tests/graphics/hardware.py --physical /dev/ttyACM0 --address 0x3d
```

This replaces the running RAM image, sends six programs in turn and compares
the installed application directory before and after. It never installs to
flash or scans the bus. Watch the display for two sequences per example.
USB can check exit status and output but cannot confirm the visible pixels.
Normal CTest runs use simulated frames only.

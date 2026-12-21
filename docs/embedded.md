# Embedded reference platform

The first CVM project is a **Raspberry Pi Pico 2 thermometer** with a
TMP102 sensor and a 128 × 64 SSD1306 display. Run it today in
[Studio](studio.md) or with `bin/cvmlab show thermometer`.
The [physical port and resident USB monitor](roadmap.md) remain planned.
Use the [hosted monitor](monitor.md) to exercise uploads, control and debugging on a development computer.
No board measurements are available yet.

## Why this board

The [RP2350](https://www.raspberrypi.com/products/rp2350/) offers a choice
of two 32-bit processor pairs at 150 MHz and 520 KiB of on-chip SRAM.
Start on one Arm Cortex-M33 core. Build a second firmware for Hazard3
RISC-V and repeat the tests with the same guest image. Leave the other
core idle until measurements justify concurrent execution.

The non-wireless Pico 2 has 4 MiB of flash and a built-in LED. Use the
[version with headers](https://www.sparkfun.com/raspberry-pi-pico-2-with-headers.html)
for breadboard development. The Feather RP2350 remains an alternate target
with an onboard STEMMA QT socket. The Metro RP2350 and STM32 NUCLEO-F446RE
remain candidates for later portability testing.

## Board connections

Use the [Pico 2 pinout](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html)
and the [pico2 SDK board definition](https://github.com/raspberrypi/pico-sdk/blob/master/src/boards/include/boards/pico2.h).
The proposed port uses I²C0. Wire the board with power disconnected.
Connect a [Qwiic to male header cable](https://www.adafruit.com/product/4209)
via the breadboard to the [TMP102 breakout, SEN-16304](https://www.sparkfun.com/sparkfun-digital-temperature-sensor-tmp102-qwiic.html).
Connect the remaining socket to the [SSD1306, LCD-23453](https://www.sparkfun.com/sparkfun-qwiic-oled-1-3in-128x64.html)
using a four-pin Qwiic cable. Leave both address jumpers as shipped.

| Pico 2 connection | Physical pin | Purpose |
| --- | --- | --- |
| 3V3(OUT) | 36 | Regulated 3.3 V supply for both breakouts |
| GND | 8 | Common ground |
| GP4 | 6 | I²C0 SDA |
| GP5 | 7 | I²C0 SCL |
| GP25 | Internal | Onboard LED on non-wireless Pico 2 |

Check each signal against the cable labels. Keep the bus at 3.3 V and
leave VBUS disconnected from the peripherals. Use a Micro-USB data cable
for board power and firmware loading. A separate SWD probe is optional
for native firmware development. The simulated profile is `sim-pico2`.

During hardware bring-up, check for seven-bit addresses `0x48` and `0x3d`
at 100 kHz before running the guest. Verify the sensor's register-zero
write followed by a repeated START and two-byte read. Check display
orientation, screen clearing and recovery after a failed sensor read.

### Alternate Feather RP2350 wiring

Use the [Adafruit pinout](https://learn.adafruit.com/adafruit-feather-rp2350/pinouts)
and the [Pico SDK board definition](https://github.com/raspberrypi/pico-sdk/blob/master/src/boards/include/boards/adafruit_feather_rp2350.h)
for `adafruit_feather_rp2350`. Confirm the board revision and SDK version
in each hardware test report. Use 3.3 V logic.

| Connection | Proposed CVM use |
| --- | --- |
| Red LED on GPIO7 | First GPIO output. The addressable NeoPixel on GPIO21 is a separate device. |
| UART0 TX GPIO0, RX GPIO1 | Initial console using an optional 3.3 V USB serial adapter and common ground. |
| USB-C data | Firmware loading, then the resident monitor, console and guest debugging. |
| STEMMA QT on I²C1 | SDA GPIO2, SCL GPIO3. Start with a sensor whose identity register can be checked. |
| SPI0 | SCK GPIO22, TX GPIO23, RX GPIO20. Choose chip select per accessory. |
| Three-pin SWD port | External probe for native firmware bring-up. Use the CVM debugger for guest source. |

The simulator uses a color-neutral `CVM_LED_USER` alias
for the existing `CVM_LED_GREEN` device ID 1. This preserves compiled
[board examples](../examples/hal/board.c) on the red LED. Advertise no
user button by default. Reserve BOOT and RESET for board control.
Keep pin numbers in the board support package. Expose only registered
services through the [HAL](hal.md) and keep interrupts in native drivers.

## What runs where

1. The desktop compiler and linker produce a CVM2 image. Keep the matching
   debug map and C sources on the host. Use the same image bytes on both CPUs.
2. The native toolchain builds [the C89 interpreter](../src/core.c) with
   the board startup code and drivers. Keep Pico SDK headers in the platform
   layer. The caller provides [VM storage](../src/cvm.h). No heap, filesystem
   or operating system is required by the interpreter.
3. For the first boot, link a read-only image into flash as in the
   [embedding test](../tests/embedded.c). Check the linker map for accidental
   SRAM copies. Later the [resident monitor](roadmap.md#resident-vm-monitor)
   will load applications independently of the firmware. The hosted
   `--standalone` option produces a desktop executable and is unsuitable
   for flashing the Pico 2.

## Initial SRAM budget

Keep the original small test configuration for cross-board comparisons.
Use the larger proposal to test the guest scanner and applications with
larger data segments. Neither configuration requires PSRAM.

| Per-instance buffer | Small comparison | RP2350 proposal |
| --- | ---: | ---: |
| Guest data and local stack | 32 KiB | 128 KiB |
| Registers and pending arguments | 1,024 words (4 KiB) | 2,048 words (8 KiB) |
| Saved calls | 128 frames (2.5 KiB) | 256 frames (5 KiB) |
| **Total VM buffers** | **38.5 KiB** | **141 KiB** |

Verify four-byte words and 20-byte frames with each compiler. The proposed
configuration leaves 379 KiB before firmware data, native stack, interrupt
handlers, USB buffers, HAL queues, debug state and any uploaded image in RAM.
Size the upload area from the link map and measured stack headroom.
Record the allowed image size separately from guest linear memory.

## Check the budget on Linux

After a normal build, run from the repository root. These flags constrain
the hosted runner without recompiling it.

```sh
bin/cvmcc -O2 examples/counter/main.c examples/counter/counter.c -o build/feather-counter.cvm
bin/cvm --verify --ram 131072 --registers 2048 --frames 256 build/feather-counter.cvm
bin/cvm --profile --ram 131072 --registers 2048 --frames 256 build/feather-counter.cvm
bin/cvmcc -O2 benchmarks/recursion.c -o build/recursion-budget.cvm
bin/cvm --profile --ram 32768 --registers 1024 --frames 128 build/recursion-budget.cvm
```

Expect `counter ok` and a zero exit status from the counter. Recursion
returns 317811, or 115 in the shell. The current optimized recursion guest
peaks at 85 register words, 28 saved frames and zero local stack bytes.
For a larger workload follow the [scanner bootstrap](bootstrap.md). On
Linux the scanner processing its own preprocessed source used 66,220 bytes
of initial RAM and peaked at 8,848 local stack bytes, 35 registers and four
saved frames. The image occupied 73,492 bytes. These host figures explain
why the larger profile is useful and may change as the scanner evolves.

## Physical verification requirement

Keep the checks below open until the
physical board is available. The [simulation lab](simulation.md) provides
repeatable guest tests in the meantime. It cannot establish timing,
electrical compatibility, USB reliability or flash recovery.

## First hardware checks

1. Confirm that the embedded counter prints `counter ok` and returns zero.
   Repeat with one register and confirm a controlled trap.
2. Check the physical LED changes state, the board reports no user button
   and a missing sensor returns a bounded error. Compare with simulation.
3. Run all four [benchmarks](benchmarks.md) on each architecture. Compare
   full return words and record image checksums, compiler flags, clock,
   board revision, flash and SRAM usage, native stack and VM peaks. Measure
   the normal interpreter separately from profiling and serial output.

## Estimate a guest budget on the host

```sh
bin/cvmcc examples/vm/recursion.c -o build/fib.cvm
bin/cvm --resources --ram 8192 --registers 512 --frames 32 build/fib.cvm
bin/cvm --profile --ram 8192 --registers 512 --frames 32 build/fib.cvm
```

The first command after compilation decodes the image without running guest
code. Image bytes are the guest storage cost, excluding the interpreter and
firmware. Initial RAM includes the data segment and reserved addresses.
The largest local area and register window describe one function. Add live
callers and staged parameters when sizing the VM. The configured byte total
sums the selected RAM, registers and saved frame capacities. It excludes
host stack, HAL state and image storage. These runner switches restrict
usable buffers within the compiled maximum. They do not resize host arrays.

The profile measures one input path. The example returns 144. Exercise
worst-case inputs separately. These figures are estimates for planning,
not board measurements.

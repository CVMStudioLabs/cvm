# Pico 2 Cortex-M33 monitor

This is experimental firmware for the **non-wireless Raspberry Pi Pico 2**.
It runs the VM on one Arm core. USB carries commands, guest console data
and instruction debugging. No SWD probe or temperature sensor is needed
for the first two exercises. The cross-build and host loopback tests are
available now. Physical USB, flash, timing and I²C checks are still pending.

## Install the monitor once

1. Use a current development build of CVM. Get `cvmmon-pico2-arm.uf2`
   from the **pico2-arm-monitor** artifact of a successful CVM Actions run
   or follow the build steps below. Save anything you need from existing
   board flash first. The monitor replaces the installed firmware and
   reserves the last 392 KiB for its own data.
2. Leave peripherals disconnected. Hold BOOTSEL while connecting a
   Micro-USB **data** cable, release it when the boot drive appears, then
   copy only the UF2 to the RP2350 drive. The drive disappears as the
   board restarts. See the [Raspberry Pi instructions](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html).
3. Find the new serial port. On Linux compare `ls /dev/ttyACM*` before and
   after plugging in. On macOS look for `/dev/cu.usbmodem*`. On Windows
   use Device Manager → Ports. Use the port owned by this board only.
   Close competing terminals. Check your serial group permissions if
   access is denied. Linux and macOS need only Python 3 for cvmctl.
   Windows source runs need `python -m pip install pyserial==3.5`.
4. Choose **Build → Pico 2 USB monitor** in Studio. Enter the port, then
   check for `pico2 Cortex-M33` and `MON1`. Ordinary Run, Debug and
   Hosted monitor remain local. A serial terminal with DTR asserted,
   115200 8N1 and local echo also works. Type `HELP` followed by Enter.
   The monitor waits silently for commands.

To recover a board, repeat BOOTSEL installation. The ROM bootloader works
independently of the guest. Replacing just the firmware can preserve old
application slots and their autorun selection. See recovery below.

## First run with the bare board

Open [blink.c](../examples/simulation/blink.c) as a source file and choose
**Build & run** in the USB monitor. Leave **Build into RAM only** checked.
Expect two blinks, four alternating LED lines and a halted result of zero.
Try **Build & debug**, **Step**, **Regs**, **Continue** and **Stop**.
A manual `STEP` during a delay must wait for the timer to expire.
Use the [monitor command reference](monitor.md) for breakpoints and console I/O.
Source stepping with DBG1 remains a hosted feature.

Alternatively, close the Studio monitor and use these commands in the
repository root after [building the desktop tools](build.md). Substitute
your actual device. No command selects or probes a port automatically.

```sh
port=/dev/ttyACM0
bin/cvmctl --port "$port" info
bin/cvmctl --port "$port" devices
bin/cvmcc -g examples/simulation/blink.c -o bin/blink.cvm
bin/cvmctl --port "$port" try bin/blink.cvm
```

## Display without a sensor

Disconnect power. Connect the SSD1306 directly to the breadboard's Qwiic
adapter. Follow the [Pico 2 wiring table](embedded.md#board-connections)
for 3V3(OUT), ground, GP4 SDA and GP5 SCL. Leave the TMP102 out.
Reconnect power and recheck the port. The [OLED example](../examples/simulation/oled_check.c)
uses the SparkFun panel address 0x3d and never requests a temperature.

```sh
bin/cvmcc -g examples/simulation/oled_check.c -lperipherals -o bin/oled_check.cvm
bin/cvmctl --port "$port" try bin/oled_check.cvm
```

Check for `OLED pattern sent`, a rectangular border, a rising diagonal and a
small solid square in the upper left. A successful transaction alone cannot
verify the visible pixels. For a panel configured at 0x3c, rebuild with
`-DCVM_OLED_ADDRESS=0x3c`. If initialization fails, disconnect power and
check the wiring, address and display controller.

Once a TMP102 is present, wire it on the same bus with power removed.
The thermometer sends five samples. With only the OLED attached, expect
`sensor unavailable` and dashes in place of the temperature.

```sh
bin/cvmcc -g examples/simulation/thermometer.c -lperipherals -lfixed -o bin/thermometer.cvm
bin/cvmctl --port "$port" try bin/thermometer.cvm
```

## Persistence and recovery

`try` runs from RAM. To persist a guest, clear the RAM checkbox before
building or use `upload`. A repeated name replaces its installed image.
The two named slots accept up to 131072 bytes each. Normal checksums
detect accidental corruption. Use only trusted local programs and USB hosts.

```sh
bin/cvmctl --port "$port" upload bin/blink.cvm blink
bin/cvmctl --port "$port" list
bin/cvmctl --port "$port" verify blink
bin/cvmctl --port "$port" run blink
bin/cvmctl --port "$port" shell
```

In the shell try `DEBUG blink`, `STEP`, `REGS`, `STOP`, then `QUIT`.
Select `AUTORUN blink` only when ready to boot unattended. With an autorun
selection, opening the serial port within three seconds of power-up
suppresses startup. If already running, use `STOP` and then `AUTORUN -`.
`REBOOT` restarts the guest selection in software. `RESET` clears the
execution session. Loss of DTR clears the connection, guest, LED, pending
delay and volatile upload. External display contents may remain visible.

## Cross-build

Use a separate CMake tree. The desktop build has no Pico SDK dependency.
Use Git, CMake, Make, Python 3, a native C++ compiler for picotool, Arm GNU
bare-metal GCC/G++, binutils, newlib and C++ headers. The first configure
can fetch picotool. These commands use [Pico SDK 2.2.0](https://github.com/raspberrypi/pico-sdk/tree/2.2.0).

```sh
git clone --depth 1 --branch 2.2.0 https://github.com/raspberrypi/pico-sdk.git build/sdk
git -C build/sdk submodule update --init --depth 1 lib/tinyusb
cmake -S platform/pico2 -B build/pico2 -DPICO_SDK_PATH="$PWD/build/sdk" -DCMAKE_BUILD_TYPE=Release
cmake --build build/pico2 --parallel 4
arm-none-eabi-size build/pico2/cvmmon-pico2-arm.elf
```

CMake checks the SDK import and initialization files, the TinyUSB device
sources and Raspberry Pi board support, and the Arm GNU executables
(gcc, g++, objcopy and objdump). GCC must locate newlib's `nosys.specs`
for the Cortex-M33. If that check fails, select a complete Arm GNU
bare-metal toolchain with newlib. A picolibc-only package can lack this
file even when the compiler is present.

Use `-DPICO_TOOLCHAIN_PATH=/path/to/toolchain` for a toolchain containing
a bin directory outside PATH. For a separate TinyUSB checkout use
`-DPICO_TINYUSB_PATH=/path/to/tinyusb`. The desktop summary and firmware
build both accept these variables and `PICO_SDK_PATH` through the
environment or `-D`. CMake caches are separate, so pass paths to each
configuration or export them in the same shell. Use a fresh firmware build
directory when changing compilers. The desktop check never imports the
SDK or downloads picotool.

The default build copies the UF2 into bin/. Native debug symbols, the
ELF map, per-function stack usage and compiler flags stay in build/pico2/.
Use the ELF with an SWD debugger for firmware work. A Release cross-build
with Arm GCC 14.2.1 used about 83 KB of flash and 293 KB of BSS. Check
the map for each build. The Cortex-M33 build uses Thumb, softfp calling
convention and hardware single precision. The VM core compiles as C90.
The SDK owns startup, USB and interrupt handlers.

## Implementation and test boundaries

- A single CDC connection accepts the shell or [MON1](monitor.md).
  The client sends `SYNC`, expects `MON1 READY`, then verifies INFO.
  SYNC clears the upload and duplicate-reply state. BEGIN and WRITE
  populate a 128 KiB SRAM buffer. STAGE verifies and exposes it as
  `RUN -` or `DEBUG -` until the next upload or disconnect. COMMIT
  verifies and installs it in flash. LOAD and XMODEM are hosted only.
- Guest RAM is 128 KiB with 2048 registers and 256 frames. A slice
  executes at most 256 instructions. Delays yield to USB. The HAL exposes
  GP25, timers, fixed and floating point and I²C0 at 100 kHz. Transfers
  allow 0x48, 0x3c and 0x3d with a 25 ms timeout per bus phase. DEVICES
  lists capabilities without polling the bus. There is no desktop file
  access, direct guest MMIO, second core or RISC-V support here.
- On a 4 MiB Pico 2, two 4 KiB directory sectors begin at offset 0x39e000.
  Three 128 KiB data banks follow. The spare receives new pages before a
  new directory generation is published. Reboot selects the newest
  checksum-valid snapshot and verifies the guest before executing it.
  Writes use SRAM pages with interrupts masked around individual SDK
  operations. Keep core 1 parked. The build checks binary size and the
  firmware checks the linked flash end before enabling storage.
- Build the desktop test-binaries target and run
  `ctest --test-dir build -R '^monitor[.]' --output-on-failure`.
  Host tests inject partial flash operations and run the board endpoint
  on a pseudo-terminal with deterministic GPIO, timer and I²C callbacks.
  Record board revision, host, port, firmware version, LED timing, display
  orientation, sensor absence, Stop latency, reconnect and power-cycle
  results during physical qualification. Real flash interruptions and
  native stack headroom remain unmeasured.

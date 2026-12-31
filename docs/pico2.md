# Pico 2 monitor for Arm and RISC-V

**Writing an application for a supported Pico 2?** Install CVM Studio and
the prebuilt monitor once. You can skip the SDK, cross-compiler and CMake.
For simulation alone, you only need Studio. See the illustrated
[Blink walkthrough](studio.md#blink-on-a-physical-pico-2) for project
creation, source debugging, flash installation and startup.

**Adding a board or changing the monitor?** Follow the
[firmware build instructions](#cross-build). Only the resident firmware
requires cross-compilation.

## Clean setup

If you see **Optional Pico 2 firmware build unavailable** while running
`./scripts/setup --clean release`, the desktop project shell still opens in
`cvm/build/`.
Choose the row that matches what you want to do.

| Goal | At the project shell prompt |
| --- | --- |
| Build Studio, run the simulator or write applications | Type `build`. No Pico SDK is needed. |
| Run applications on a supported Pico 2 | Type `build`, then [install the prebuilt monitor](#install-the-monitor-once). |
| Compile the resident monitor yourself | Type `exit`. On x86-64 Linux, check the [prerequisites](#cross-build), then run `./scripts/setup --install-pico2 release` from the repository root. In the new shell type `build pico2`. |

**Treat `build/` as disposable.** A clean setup deletes that directory,
both CMake caches and the generated files in `bin/` and `lib/`. It leaves
the SDK and toolchain in `~/.local/opt/cvm-pico2/` intact. CMake checks
that location automatically on every fresh setup. If your previous
installation was inside `build/`, repeat the one-time installation.

After installing the tools, start from the repository root. If the project
shell is already open, run `cmake ..` there to refresh the summary and
skip directly to `build pico2`. Otherwise run these commands in sequence.

```sh
./scripts/setup --clean release
# At the project shell prompt in cvm/build/
build pico2
ls -lh ../bin/cvmmon-pico2-arm.uf2
```

`build pico2` configures the firmware build directory when needed and
creates the Release UF2. It never flashes a board. The plain `build`
command builds only the desktop suite.

## What runs where

| What you build | Tool | Output | Runs on |
| --- | --- | --- | --- |
| C or BASIC application | Studio or the CVM command-line tools | Portable bytecode (`.cvm`) | The VM on the board or in the simulator |
| Resident monitor firmware | Arm or RISC-V GCC and Raspberry Pi Pico SDK | Board image (`.uf2`) | Pico 2 Cortex-M33 or Hazard3 |
| Desktop tools from source (optional) | [Native desktop build](build.md) | Studio, compilers, VM and utilities | Your computer |

CVM distributes the compiled board support **inside the monitor UF2**.
It contains the VM, monitor, CVM hardware drivers and the compiled parts
of the Raspberry Pi Pico SDK and TinyUSB they use. You only need the full SDK to build
firmware, for example to add support for a new Raspberry Pi board.

Starting with Studio 0.1.1, all six desktop downloads include the matching
Cortex-M33 monitor. No separate download or GitHub sign-in is needed. Once installed, the monitor stays on the
board while Studio sends new applications over USB. Reflash the UF2 only
to install, update or recover the monitor.

This experimental image targets the **non-wireless Raspberry Pi Pico 2**.
On Linux, the Hardware Device Monitor and integrated debugger have been tested with
Blink on a physical Pico 2, both standalone and as a project.
Flash recovery, timing and I²C still need hardware qualification. The first two
exercises need no SWD probe or temperature sensor.

## Choose a processor

The non-wireless Pico 2 can boot either monitor. **Arm Cortex-M33** is the
default. **RISC-V Hazard3** runs the same VM on one RISC-V core using
software floating point. It uses the same guest bytecode, flash layout,
USB commands and **Pico 2 (Hardware)** target. No project conversion or
permanent processor selection is required. The simulator models peripherals
and guest behavior, not native processor timing.

Starting with v0.1.17, all six Studio packages include both monitors.
Upgrade Studio before switching to Hazard3. Versions through v0.1.16
ship Arm only and reject Hazard3 over USB. Updating Studio leaves the
running firmware unchanged. You can keep using a compatible Arm monitor.
To switch back, save and install the Arm image with the same steps.
The selector chooses a file. **Test connection** reports the running CPU.

## Install the monitor once

1. [Install Studio](install.md) for your computer. Choose **Help → Connect
   your Pico 2…**. Under **Firmware processor**, select Arm Cortex-M33
   (`cvmmon-pico2-arm.uf2`) or RISC-V Hazard3 (`cvmmon-pico2-riscv.uf2`).
   Choose **Save monitor UF2…** and save the selected file to
   Downloads. This works offline, including inside the Linux AppImage.
   The bundled file is under `sdk/bin` (under `Contents/Resources` on
   macOS). From a source checkout, [build the UF2](#cross-build) first.
   Back up anything you need from existing board flash first.
   The monitor replaces the installed firmware and reserves the last
   392 KiB for its own data.
2. Leave peripherals disconnected. Hold BOOTSEL while connecting a
   Micro-USB **data** cable, release it when the boot drive appears, then
   copy only the UF2 to the RP2350 drive. The drive disappears as the
   board restarts. See the [Raspberry Pi instructions](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html).
3. Find the new serial port. On Linux compare `ls /dev/ttyACM*` before and
   after plugging in. On macOS look for `/dev/cu.usbmodem*`. On Windows
   use Device Manager → Ports. Use the port owned by this board only.
   Close competing terminals. If Studio finds a port but cannot open it,
   check [USB troubleshooting](#usb-troubleshooting) below.
   Linux and macOS need only Python 3 for cvmctl.
   Windows source runs need `python -m pip install pyserial==3.5`.
4. Choose **Build → Hardware Device Monitor** in Studio. Confirm or enter the
   port if prompted, then check for `pico2 Cortex-M33` or `pico2 Hazard3` plus `MON1`. Run and Debug release an idle hardware monitor automatically. A serial terminal with DTR asserted,
   115200 8N1 and local echo also works. Type `HELP` followed by Enter.
   The monitor waits silently for commands.

To recover a board, repeat BOOTSEL installation. The ROM bootloader works
independently of the guest. Replacing just the firmware can preserve old
application slots and their autorun selection. See recovery below.

## USB troubleshooting

A Pico can run Blink from flash while the computer denies serial access.
Unplugging the board removes its Linux device node and any temporary
permissions on it. Reconnecting creates a new node, even if the path is
still `/dev/ttyACM0`. Detecting the port only requires USB metadata.
An access error by itself is no reason to reinstall the monitor.

### Linux permissions after reconnecting

1. Close Studio's Hardware Device Monitor and other serial terminals. Find the port
   that belongs to this board. Replace the example path if necessary.

   ```sh
   ls -l /dev/serial/by-id/
   port=/dev/ttyACM0
   ls -l "$port"
   id -nG
   id -nG "$USER"
   ```

2. Read the group column in the file listing. For example,
   `crw-rw---- ... root dialout` means members of `dialout` can read
   and write the port. The first `id` command shows the current shell's
   active groups. The second looks up the account's configured groups.

   - **Only the second lists dialout.** Membership is already saved.
     Save your work, log out of the entire graphical desktop, then log
     back in. A new terminal, a new shell or a Studio restart inside the
     old session usually inherits the old groups. Locking the screen
     also leaves that session running.
   - **Neither lists dialout.** If the port belongs to `dialout` and
     you want ongoing access to **all devices accessible by that group**,
     run `sudo usermod -aG dialout "$USER"` once. This adds membership
     while keeping existing groups. Log out of the desktop and back in.
     For a different device group, check your distribution's access policy
     before changing membership.
   - **Both list dialout.** Check the current port path and access with
     the commands below. If denied, inspect `getfacl /dev/ttyACM0`
     and any application sandbox restrictions.

3. In a terminal after login, check the active groups and the port
   permissions. Run these commands as the same user who starts Studio.

   ```sh
   id -nG
   port=/dev/ttyACM0
   test -r "$port" && test -w "$port" && echo "Port access OK"
   ```

4. Reopen Studio and choose **Build → Hardware Device Monitor…**. Confirm
   the correct port. Expect `pico2 Cortex-M33` or `pico2 Hazard3` plus `MON1`. After an
   autorun test, look for **Automatic** in the Startup column of the blink row. This
   checks the saved selection without reinstalling Blink.

For a temporary grant on one verified device, if `setfacl` is installed,
run `sudo setfacl -m u:"$USER":rw /dev/ttyACM0`. This gives your user
read and write access until the device is unplugged or recreated. Studio
and setup never change permissions or group memberships.

### Other connection failures

| Message | Next step |
| --- | --- |
| Port busy | Stop any active debug session. Close other Studio instances, serial terminals and monitors. On Linux, `fuser /dev/ttyACM0` can identify the owner. |
| Port not found or USB connection lost | Check the data cable, reconnect normally without BOOTSEL and select the new port in **Build → Pico 2 USB port…**. |
| Monitor timed out or invalid reply | Check the selected board, close competing serial tools and retry. Confirm that the Pico is running the CVM monitor. |
| Incompatible firmware | Check that the board is a Pico 2 with a supported Arm or RISC-V monitor. If INFO lists MON1 without DBG1, update the UF2 for source debugging. |
| Windows access denied | Close other COM port users and check the port number in Device Manager. Windows can report an occupied port as access denied. |

## First run with the bare board

1. Close serial terminals and stop any active monitor guest. Open
   [blink.c](../examples/simulation/blink.c) using **File → Open file**.
2. In the main window's **Target** pull-down choose **Pico 2 (Hardware)**.
   **Pico 2 (Simulator)** runs locally. The controls are active
   when a buildable source or project is open and execution is stopped.
3. Click **Run** (F5). On the first USB connection, if Studio detects
   one Pico serial port, it fills in its name. Check that it belongs to this board. With multiple matches,
   enter one of the listed names. With no match, type the port you found
   during installation. Click **OK** to use this port until Studio closes.
   Run and Debug reuse it after Stop. To switch boards or clear the choice
   use **Build → Pico 2 USB port…**. No port is saved to disk.
4. Expect two blinks, four alternating LED lines in **Console**, and
   exit code zero. **Stop** interrupts a running guest. Closing Studio
   or stopping a run does not install the application in flash.

For the low-level controls, open **Build → Hardware Device Monitor** separately.
Leave **Build into RAM only** checked. Expand **Advanced** and try **Build & instruction debug**, **Step**,
**Regs**, **Continue** and **Stop**.
A manual `STEP` during a delay must wait for the timer to expire.
Use the [monitor command reference](monitor.md) for breakpoints and console I/O.
For C source lines, locals and breakpoints use the integrated debugger below.

## Debug Blink on a physical Pico 2

1. Use the current Studio and monitor together. A monitor that lists
   `MON1` alone can still run Blink. Source debugging requires **DBG1**
   in the INFO reply. To check from the checkout root on Linux, close
   any serial terminal and run `bin/cvmctl --port /dev/ttyACM0 info`
   with your actual port. If DBG1 is missing, install the current
   `bin/cvmmon-pico2-arm.uf2` using BOOTSEL as described above.
2. Start Studio. Open `examples/simulation/blink.c` via **File → Open file**,
   or use **File → Open examples → GPIO and timing → Blink twice**.
   Choose **Pico 2 (Hardware)** in Target and **Debug** in Build type.
3. Click the gutter beside `delay_ms(250);` in the editor. A breakpoint
   should appear. Stop any previous guest. Studio releases an idle hardware monitor automatically.
4. Click **Debug** (F6). Confirm the port if prompted. Studio compiles,
   verifies and uploads a temporary image to RAM.
   No application slot or autorun setting is written. A mismatch or
   unsupported monitor stops the session. There is no simulator fallback.
5. At entry, click **Continue**. Expect the green LED to stay on and the
   delay line to be highlighted. **Locals** should show `edge = 0` and the
   console should contain `LED on`. Select the local and choose
   **Debug → Watches → Watch selected local**.
6. Choose **Step over** to execute the delay, then **Continue** to reach
   the next iteration. Expect the LED to be off and `edge = 1`. Use
   **Step into** and the **Stack** tab to inspect a call. **Step out**
   returns to the caller. The physical clock runs while you are paused.
7. **Restart** starts the RAM program again. **Stop** ends the source
   session and releases USB. Close and reopen the connection after an
   unplug or a timeout. If a temporary Linux port permission was granted,
   reconnecting creates a new device node. Check its permissions again.

To debug once while **Pico 2 (Simulator)** is selected, use
**Debug → Debug Pico 2 over USB…**. It leaves the selected target unchanged.
The separate **Build → Hardware Device Monitor** window still provides VM
instruction stepping, registers and flash management. The integrated
debugger steps CVM guest code. Debugging the native firmware itself
requires a separate tool such as an SWD probe.

### Run Blink from a terminal

Close the Studio monitor and use these commands in the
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
For text, shapes, bitmaps and the Studio examples, see [OLED graphics in C and BASIC](graphics.md).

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

## AHT30 and SSD1306 on one bus

This C example requires the physical Pico 2 and a monitor built with AHT30
support. The v0.1.20 release predates this driver. Build the host tools,
peripheral archive and monitor from the same checkout. The general Pico 2
simulator does not model this sensor.

Disconnect USB and any other power before wiring. Use a 3.3 V compatible
AHT30 breakout. Connect both boards in parallel, matching signal names
even if the headers put them in different orders.

| Both breakouts | Pico 2 | Physical pin |
| --- | --- | --- |
| 3V3 / VCC | 3V3 OUT | 36 |
| GND | GND | 8 |
| SDA | GP4 | 6 |
| SCL | GP5 | 7 |

Reconnect and set `port` to the monitor's serial port. From the source root
run `bin/cvmctl --port "$port" devices`. Look for `38` in the allowed list.
This reports monitor support even when the sensor is disconnected. If it
is missing, update the monitor before troubleshooting the wiring.

```sh
bin/cvmcc -DAHT30_SAMPLES=5 examples/peripherals/aht30.c -lperipherals -lguest -o build/aht30.cvm
bin/cvmctl --port "$port" try build/aht30.cvm
```

The [example](../examples/peripherals/aht30.c) uses OLED address `0x3d`.
For `0x3c`, add `-DCVM_OLED_ADDRESS=0x3c` to the compiler command.
The command above requests five Celsius readings. For Fahrenheit add
`-DAHT30_FAHRENHEIT=1` to the compiler command and rebuild. The selection
applies to both USB and the OLED. The sensor API always returns Celsius.

Omit `-DAHT30_SAMPLES=5` for continuous sampling, the default in the source.
Use Studio Run on Pico 2 (USB) and Stop for an open-ended RAM session.
The CLI `try` command has a 30-second default timeout, so use a finite
sample count for it or increase `--timeout` to cover the requested run.

The default header is **CVM Studio**. Add `-DAHT30_STATUS=1` to show
LIVE, ECO or DONE and a counter that wraps from 9999 to 1. The normal
update interval measured about 2.3 seconds including the two-second
pause, conversion and display transfer. A powered OLED retains its
last frame even after a stop or disconnect. Check the counter or USB
output for new readings.

### Optional thermometer power management

For a standalone Fahrenheit display, build from the source root with

```sh
bin/cvmcc -DAHT30_FAHRENHEIT=1 -DAHT30_ECO=1 examples/peripherals/aht30.c -lperipherals -lguest -o build/eco.cvm
```

Test in RAM before replacing an installed image. For a short USB test,
add `-DAHT30_SAMPLES=7 -DAHT30_STATUS=1` to the build above and run
`bin/cvmctl --port "$port" --timeout 45 try build/eco.cvm`. Expect five
bright readings, a dimmer sixth reading labelled ECO, then DONE about
ten seconds later. Rebuild without the sample limit before installing.
See [Persistence and recovery](#persistence-and-recovery) for startup.

ECO sets the SSD1306 contrast from 127 to 16 and increases the pause
between samples from two to ten seconds. The screen stays readable
without a wake button. The next `oled_begin` restores normal contrast.
See the [SSD1306 contrast command, section 10.1.7](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=36).
The display simulator tracks the setting but renders monochrome pixels.

### Processor sleep between readings

The Pico 2 monitor advertises `SLEEP1` in `bin/cvmctl --port "$port" info`.
The original v0.1.20 release lacks it. If the marker is absent, install
a monitor built with this feature for Arm or Hazard3. Existing guests
need no rebuild. C `delay_ms(10000)` and BASIC `DELAY_MS 10000` both
yield the processor. A loop repeatedly reading the clock keeps it busy.

During a guest delay the firmware uses Pico SDK `sleep_until` with an
absolute timer deadline. It checks for a serial connection at intervals
of up to 50 ms, or for commands at intervals of up to 1 ms with CDC open.
It drains incoming data before waiting. Debugger delay heartbeats continue.
Stop, reset and serial disconnect cancel the delay. The SDK may briefly
spin near the deadline or if no timer alarm is available. Timers and USB
stay powered. This is timed core sleep, not dormant mode or a shutdown.

To check the ECO example, close the serial connection and power cycle
without BOOTSEL after selecting automatic startup. Allow three seconds
for the monitor's startup window. Expect five bright readings followed
by a dimmer display updating about every ten seconds. The overlay is
optional. Warm the sensor briefly to see changing values. To check USB
responsiveness, connect during the long wait and request STATUS in the
monitor shell. Closing the session stops the guest, so power cycle again
to resume unattended operation.

For a power comparison, use the same application, brightness, supply
voltage and instrumentation with the old and new monitors. Keep USB data
disconnected, exclude the bright startup interval and average current
over several whole measurement cycles. Include the OLED and sensor.
Timing checks alone cannot establish battery life.

### Sensor API

Include `<sensors/aht30.h>`, wait at least 100 ms after power-up and call
`aht30_sample(&temperature, &humidity)` with two distinct integers.
On success, 235 means 23.5 °C and 518 means 51.8 % RH respectively.
On error neither output changes. If the OLED fails, try the display-only
test first. For a missing sensor check the sensor supply, ground and bus
connections with power off. A timeout can mean the sensor stayed busy.
A checksum failure invalidates the reading. Check for loose or long leads
before retrying.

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

## Verify Hazard3 on a physical board

On a Linux host with Studio closed, replace the sample port with your own.
Run from a built source tree. Stop the current program first. These tests
take over the VM, toggle GP25 and replace RAM contents. They do not install
applications. Leave external peripherals disconnected.

```sh
port=/dev/ttyACM0
bin/cvmctl --port "$port" info
bin/cvmctl --port "$port" list
bin/cvmcc -g examples/basic/blink.bas -lperipherals -lfixed -o build/rv-blink.cvm
bin/cvmctl --port "$port" try build/rv-blink.cvm
xvfb-run -a python3 tests/studio/usb_debug.py "$PWD/bin" --physical "$port" Hazard3
```

Expect `pico2 Hazard3`, two LED on/off pairs, result 0 and a C breakpoint
with `edge = 0`. The optional Tk check needs Xvfb and Python Tk. It runs
C Blink, steps into and out of a call, restarts, edits a local in RAM,
finishes and compares application listings. Use `Cortex-M33` as the last
argument for Arm. In Interactive select the hardware target, check `:board`,
submit `DIM x = 42` in BASIC or `int x = 42;` in C, then `:debug`,
`x * 2`, `:locals` and `:continue`. Expect x = 42 and result 84.

A physical non-wireless Pico 2 passed C and BASIC Blink, C source debugging,
and both Interactive sessions (paused globals, error recovery and reconnect)
over Linux USB. The pre-existing 284-byte Arm-installed Blink retained its
autorun flag and verified after switching to Hazard3. On reconnecting power
without BOOTSEL, the LED blinked twice. The board again reported Hazard3
and Blink verified. See [hardware benchmarks](benchmarks.md#physical-pico-2).
This check does not qualify I²C, interrupted flash writes or multicore operation.

## Build the RISC-V monitor

On x86-64 Linux, prepare the host packages, SDK 2.2.0 and TinyUSB as in
[Cross-build](#cross-build). Reuse those from `scripts/setup --install-pico2`
if present. That installer includes Arm tools. The Hazard3 target uses a
separate Raspberry Pi GCC 16.1.0 toolchain with newlib. From the repository
root, the following downloads and checks the archive before extracting
under your home directory. Use a fresh directory on first install.
The toolchain survives clean builds. There are no system path changes.

```sh
(
  set -eu
  tools="$HOME/.local/opt/cvm-pico2"
  rv="$tools/riscv-16"
  mkdir -p "$tools"
  wget -O "$tools/riscv.tar.gz" https://github.com/raspberrypi/pico-sdk-tools/releases/download/v2.3.1-0/riscv-toolchain-16-x86_64-lin.tar.gz
  (cd "$tools" && echo 'fc36f1b37f99de54a358115443638023de34e15fe199e718e50cca4d212e7e9f  riscv.tar.gz' | sha256sum -c -)
  mkdir "$rv"
  tar -xzf "$tools/riscv.tar.gz" -C "$rv"
  "$rv/bin/riscv32-pico-elf-gcc" --version
)
```

After setup, or after removing `build/`, run the following block. Adjust
the SDK path if you used a custom location. The desktop dependency summary
covers the default Arm target. The RISC-V build checks its own tools.
The SDK can fetch picotool on the first build as described below.

```sh
tools="$HOME/.local/opt/cvm-pico2"
cmake -S . -B build -DPICO_SDK_PATH="$tools/pico-sdk" -DPICO_RISCV_TOOLCHAIN_PATH="$tools/riscv-16"
cmake --build build --target pico2-riscv
ls -lh bin/cvmmon-pico2-riscv.uf2
```

Native objects and symbols are under `build/pico2-riscv/`. The Arm target
remains `pico2`. Build desktop tools separately before exporting with
`bin/cvmstudio --save-pico2 monitor.uf2 --pico2-cpu riscv`. Choose a new
file name. To uninstall only the cross-compiler remove the extracted
`riscv-16` directory and downloaded `riscv.tar.gz` under the tools path.

## Cross-build

This section is for **firmware developers**. Cross-compilation means that
the compiler runs on your computer and produces native instructions for
the board. The resident monitor is CVM source code in `src/monitor/` and
`platform/pico2/`. The [firmware build file](../platform/pico2/CMakeLists.txt)
combines it with our VM and hardware abstraction layer. Raspberry Pi
supplies startup code and hardware libraries through the Pico SDK.
TinyUSB supplies USB support. The selected cross-compiler builds those components
and CVM into one image. You do not need to build the SDK separately.

For a new board, start with the [Pico 2 port](../platform/pico2/).
Its CMake project selects `pico2` with `rp2350-arm-s` or `rp2350-riscv`. A port
needs the target's native toolchain, hardware bindings and flash layout.
Use the SDK appropriate to that board.

### 1. Prepare the build computer

These instructions cover **x86-64 Debian or Ubuntu Linux**. The installer
uses the Linux x86-64 Arm GNU archive. For other hosts use the manual
instructions with a host-specific compiler. Leave the board unplugged.
If the project shell is open, type `exit` first.

Check your system and available home directory space. Expect `Linux`,
`x86_64` and at least 2 GiB free for tools and temporary files, plus
room for the checkout and build. Use an account allowed to execute
programs in its home directory.

```sh
uname -s
uname -m
df -h "$HOME"
```

On a fresh machine, the following **optional system-wide changes** require
administrator privileges. Skip them if these packages are already present.
The first command refreshes the package index. The second asks the system
package manager to install the native C/C++ compilers, Make, CMake,
Python, Git, HTTPS certificates, downloader, checksum and extraction
utilities. Review the package manager's proposed changes before accepting.
CVM setup never runs these commands.

```sh
sudo apt update
sudo apt install build-essential cmake git python3 wget ca-certificates coreutils tar xz-utils
```

For a new checkout, run these commands in the directory where you want
the `cvm/` source tree. If you already have it, change to its root instead.

```sh
git clone https://github.com/CVMStudioLabs/cvm.git
cd cvm
```

### Automatic installation

Use this option **or** the manual steps 2 and 3 below. Ordinary
`./scripts/setup release` and `./scripts/setup --clean release` check for
the tools without installing them. The optional installer only uses
the default locations. If you set `PICO_SDK_PATH`, `PICO_TINYUSB_PATH`
or `PICO_TOOLCHAIN_PATH`, keep those paths and use ordinary setup, or
unset those variables in this terminal before requesting the default install.

```sh
./scripts/setup --install-pico2 release
```

Read the plan printed in the terminal. **Type `yes` and press Enter**
to approve. Press Enter alone to cancel before downloads, cleanup or
CMake configuration. You can combine the options as
`./scripts/setup --install-pico2 --clean release`. This deletes the
checkout's `bin/`, `build/`, `lib/`, `doc/out/`, `share/` and `temp/`
only after the installer succeeds. Use this form to discard old CMake
path selections if you previously configured a different toolchain.

#### What gets installed and why

All paths in the table are relative to **`$HOME/.local/opt/cvm-pico2/`**.
Setup creates this directory if necessary. The tools are shared by
checkouts using this account. No shell profile, permanent PATH, system
package, USB device or board flash is changed by the installer.

| Source and version | Destination | Purpose |
| --- | --- | --- |
| [Raspberry Pi Pico SDK 2.2.0](https://github.com/raspberrypi/pico-sdk/tree/2.2.0) | `pico-sdk/` | Shallow Git checkout of startup code, board definitions, drivers and CMake support |
| [TinyUSB at the SDK revision](https://github.com/hathach/tinyusb/tree/86ad6e56c1700e85f1c5678607a762cfe3aa2f47) | `pico-sdk/lib/tinyusb/` | The SDK submodule for the monitor's USB serial connection |
| [Arm GNU 14.2.Rel1 archive](https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi.tar.xz) | `arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi/` | Separate native Linux executables that compile and link Cortex-M33 firmware, plus headers and newlib |
| [Raspberry Pi picotool 2.2.0](https://github.com/raspberrypi/picotool/tree/2.2.0) | `picotool-cache/` | **Later, during the first firmware build**, the SDK can fetch and compile this host tool to generate UF2 files if no suitable copy is available |

The installer checks the following Git revisions and compares the new
Arm download with the pinned [Arm SHA-256 checksum](https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi.tar.xz.sha256asc)
before extracting the archive.

```text
Pico SDK  a1438dff1d38bd9c65dbd693f0e5db4b9ae91779
TinyUSB   86ad6e56c1700e85f1c5678607a762cfe3aa2f47
Arm SHA   62a63b981fe391a9cbad7ef51b17e49aeaa3e7b0d029b36ca1e9c3b2a9b78823
```

New tools are checked in a temporary `.install.*` directory under the
same parent before being moved into place. The installer removes its
temporary directory, Wget HSTS cache and archive on normal exit or failure. A checksum
error stops extraction. Check connectivity and retry the same command.
Do not disable verification.

Repeated installs reuse matching destinations. Setup checks Git HEADs
and required files, looks for compiler tools and runs the compiler to
check GCC 14.2.1 and newlib's `nosys.specs`. These checks do not authenticate
existing files or discard local edits. Use only trusted installations.
If a destination is incomplete or incompatible, inspect it and move
it aside before retrying. Setup never updates or replaces it.

#### Verify and build

After confirmation and installation, setup configures the desktop tree
and starts the project shell in `cvm/build/`. Look for
`Pico 2 firmware    Prerequisites found`. Run these commands there.

```sh
tools="$HOME/.local/opt/cvm-pico2"
git -C "$tools/pico-sdk" rev-parse HEAD
git -C "$tools/pico-sdk/lib/tinyusb" rev-parse HEAD
"$tools/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi/bin/arm-none-eabi-gcc" --version
build pico2
ls -lh ../bin/cvmmon-pico2-arm.uf2
exit
```

Compare the revisions above and look for GCC 14.2.1. A successful
build ends with `Built target pico2`. It does not flash the board.
On future visits use `./scripts/setup release` followed by `build pico2`.
You can now skip the manual installation instructions.

#### Remove the tools

Exit the project shell. Check for personal files or changes in the SDK
and confirm that other checkouts do not need these tools. To disable
automatic discovery while retaining a backup, run the following once.

```sh
tools="$HOME/.local/opt/cvm-pico2"
ls -la "$tools"
mv -T -i "$tools" "$tools.backup"
```

Run `./scripts/setup --clean release` from the repository root to
clear cached paths and generated outputs. To reclaim disk space, use
your file manager to delete only the reviewed backup directory.
System packages installed separately with apt remain installed.

### Manual installation

If you prefer to perform each download yourself, complete step 1 above,
then run steps 2 through 4 in one terminal from the repository root.
Start with unused destination paths. Stop on any error.

#### 2. Install the Raspberry Pi Pico SDK and TinyUSB

Use the [Pico SDK 2.2.0 source](https://github.com/raspberrypi/pico-sdk/tree/2.2.0).
This one SDK supports multiple Raspberry Pi boards, including Pico 2.
The submodule command checks out the TinyUSB revision selected by the SDK.

```sh
tools="$HOME/.local/opt/cvm-pico2"
mkdir -p "$tools"
git clone --depth 1 --branch 2.2.0 https://github.com/raspberrypi/pico-sdk.git "$tools/pico-sdk"
git -C "$tools/pico-sdk" submodule update --init --depth 1 lib/tinyusb
git -C "$tools/pico-sdk" rev-parse HEAD
git -C "$tools/pico-sdk/lib/tinyusb" rev-parse HEAD
```

Compare both revisions with the values above before proceeding.

#### 3. Install the Arm GNU Toolchain

Choose **arm-none-eabi**, the bare-metal target. The archive below is
Arm GNU 14.2.Rel1 for an x86-64 Linux computer. For another host, choose
the matching host package from [Arm GNU Toolchain downloads](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
and follow [Custom installation paths](#custom-installation-paths). The toolchain must include
GCC, G++, binutils, C++ headers and newlib.

```sh
(
  set -e
  cd "$tools"
  base=https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel
  archive=arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi.tar.xz
  test ! -e "$archive" && test ! -e "$archive.sha256asc" || exit 1
  wget -nv "$base/$archive.sha256asc"
  wget -nv "$base/$archive"
  sha256sum -c "$archive.sha256asc"
  tar -xf "$archive"
  rm -- "$archive" "$archive.sha256asc"
)
```

Check that the checksum reports `OK` before continuing. The parentheses
keep your shell in the CVM repository root.

#### 4. Configure and build the resident monitor

For the project shell, follow [Clean setup](#clean-setup). To build the
firmware directly from the repository root without the desktop project,
use these commands. The paths in steps 2 and 3 are detected automatically.

```sh
tools="$HOME/.local/opt/cvm-pico2"
arm="$tools/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi"

"$arm/bin/arm-none-eabi-gcc" --version
cmake -S platform/pico2 -B build/pico2 -DCMAKE_BUILD_TYPE=Release
cmake --build build/pico2 --parallel 4
"$arm/bin/arm-none-eabi-size" build/pico2/cvmmon-pico2-arm.elf
ls -lh bin/cvmmon-pico2-arm.uf2
```

Look for `Pico 2 firmware    Prerequisites found` during configuration.
The SDK can download and build `picotool` with your computer's native
C++ compiler on the first run. It uses that tool to generate the UF2.
For the default user installation, the SDK keeps its downloaded tool
under `~/.local/opt/cvm-pico2/picotool-cache/`.

The file to [install on the board](#install-the-monitor-once) is
**`bin/cvmmon-pico2-arm.uf2`**. The ELF with native debug symbols, linker
map and stack usage reports stay in `build/pico2/`. Use the ELF with an
SWD debugger when debugging the firmware itself.

### Custom installation paths

For tools installed elsewhere, export the following variables **before**
running `scripts/setup` or CMake. Substitute your actual directories.
Put these exports in your shell startup file to keep them across new
terminal sessions. A path passed only with `-D` disappears with its cache.

```sh
export PICO_SDK_PATH="/path/to/pico-sdk"
export PICO_TOOLCHAIN_PATH="/path/to/toolchain-containing-bin"
```

### Rebuilds and troubleshooting

The desktop and firmware projects have independent CMake caches.
After a clean setup, use `build pico2` in the project shell or
`cmake --build build --target pico2` from the root. Once both build
directories exist, you can rebuild either directly.

| Current directory | Rebuild firmware | Rebuild desktop tools |
| --- | --- | --- |
| CVM repository root | `cmake --build build/pico2 --parallel 4` | `cmake --build build --parallel 4` |
| `cvm/build/` | `cmake --build pico2 --parallel 4` | `cmake --build . --parallel 4` |

- **Desktop summary says firmware unavailable.** Desktop builds and
  application development still work. See [Clean setup](#clean-setup) to
  choose the next command.
- **Missing SDK or TinyUSB.** Check that `PICO_SDK_PATH` points to the SDK
  root and repeat the submodule command. For a separate checkout, set
  `PICO_TINYUSB_PATH` to the TinyUSB root.
- **Missing `nosys.specs`.** Some distribution packages use picolibc
  alone. Install the newlib toolchain in step 3. When switching compilers,
  configure a fresh firmware directory such as `build/pico2-new` and use
  that same directory in the build command.
- **Missing UF2 after cleaning.** The desktop clean target removes the
  shared `bin/` directory. Rebuild the firmware to copy the UF2 back.

## Implementation and test boundaries

A Release build with Arm GCC 14.2.1 used about 83 KB of flash and 293 KB
of BSS. Check the map for each build. The Cortex-M33 build uses Thumb,
the softfp calling convention and hardware single precision. The VM core
compiles as C90. The SDK owns startup, USB and interrupt handlers.

- A single CDC connection accepts the shell or [MON1](monitor.md).
  The client sends `SYNC`, expects `MON1 READY`, then verifies INFO.
  SYNC clears the upload and duplicate-reply state. BEGIN and WRITE
  populate a 128 KiB SRAM buffer. STAGE verifies and exposes it as
  `RUN -` or `DEBUG -` until the next upload or disconnect. COMMIT
  verifies and installs it in flash. LOAD and XMODEM are hosted only.
- Guest RAM is 128 KiB with 2048 registers and 256 frames. A slice
  executes at most 256 instructions. Delays yield to USB. The HAL exposes
  GP25, timers, fixed and floating point and I²C0 at 100 kHz.
  The guest exit service halts only the application. BASIC array bounds
  checks need this service even when every index is valid. If an older
  board rejects an array program with `unbound native function`, update
  the monitor before running it again. I²C transfers
  allow 0x48, 0x3c and 0x3d with a 25 ms timeout per bus phase. At 0x38
  only the AHT30 trigger (AC 33 00) and a direct seven-byte read with
  selector zero are allowed, with the same timeout. DEVICES
  lists capabilities without polling the bus. There is no desktop file
  access, direct guest MMIO, or second core here.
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

## Interactive RAM sessions

A monitor advertising **CELL1** supports the [interactive guide](repl.md).
Use the matching UF2 built from this revision. Sessions own the USB port
until reset or exit and never install a startup program. Console output
supports integer PRINT and printf. The stream adapter provides console
output and flush only. It cannot open files on the workstation.

## Scan I²C bus

Use **Help → Connect your Pico 2… → Scan I²C bus…** with the physical Pico 2
connected normally. Stop running or paused programs, reset a USB Interactive
session and close other serial tools first. Use an idle, single-controller
bus with 3.3 V pull-ups. Disconnect power before changing wiring.

Confirm the prompt only if address probing is appropriate for every attached
device. The monitor temporarily takes control of GP4 (SDA) and GP5 (SCL).
It sends a write-direction address and STOP without a register or payload,
skipping reserved addresses. Even an address-only transaction may affect
some devices. The scan stops on a held line and restores I²C0.

The result lists acknowledgments, in hex and decimal. An address suggests
a possible device, never a confirmed identity. Some devices may not respond.
For a known SSD1306 select its address in **Project settings → Hardware**.
Scanning leaves project settings, guest permissions and flash unchanged.
**Test connection** and **devices** report capabilities without probing.

The physical monitor must advertise `SCAN1` in **INFO**. Older monitors
continue to support their existing operations. Install a newer UF2 with
that capability to enable scanning. The equivalent explicit console command
is `bin/cvmctl --port /dev/ttyACM0 scan` (replace the port as needed).
Without a port, `bin/cvmctl scan` lists modeled addresses only.

### Check OLED monitor support

**Connect your Pico 2 → Test connection** reads monitor capabilities without
probing GP4/GP5. Permitted addresses describe guest access only. **Monitor
details…** includes the raw device report. If SCAN1 is missing, ordinary OLED
Run and Debug do not require it. To enable scanning, check the processor
selection and use **Save upgrade UF2…**, then follow the installation steps
above. The selector follows the detected CPU until you choose one manually.
Saving a file to your computer does not install firmware.

### Use an acknowledged OLED address

With an idle Pico 2 project open, choose **Scan I²C bus…** and read the warning
before probing. An ACK confirms only that something responded. Verify the device
from its markings or datasheet. After closing the results choose **Review OLED
0x3C…** or **Review OLED 0x3D…** for the matching response. Hardware opens with
the display and peripherals library staged. **Cancel** discards the selection.
**Save settings** applies it. Use CVM_OLED_ADDRESS in code so a hardcoded
address does not override your choice. Scans never change the monitor allowlist.

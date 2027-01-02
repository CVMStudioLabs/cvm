# Simulation lab

Run guest C on a virtual Raspberry Pi Pico 2 with a TMP102 temperature input
and an SSD1306 display. No device, credentials or network access are
needed for these exercises. Both peripherals are reference examples.
Physical testing on the [reference board](embedded.md) remains required
before claiming hardware support.

## First run

After a normal build, run from the checkout root. The optional `cvmlab`
launcher uses Python 3.8 or newer and only its standard library. There is
also a [C89 tool workflow](#direct-tool-workflow) without Python.

```sh
bin/cvmlab list
bin/cvmlab run thermometer
bin/cvmlab show thermometer
bin/cvmlab debug thermometer
```

The thermometer is the default project. Run `bin/cvmlab show weather`
for the original Feather and EMC2101 example.

The [thermometer example](../examples/simulation/thermometer.c) takes five
measurements. Four one-second delays advance virtual time without sleeping.
The guest uses [fixed-point math](fixed.md) to convert signed sixteenths
into decimal digits shared by the console and OLED.
The [trace](../examples/simulation/thermometer.trace) disconnects the sensor at
two seconds and reconnects it one second later. Expect these lines.

```text
23 C
-5.0625 C
sensor unavailable
12.5 C
27 C
```

`show` also prints each captured frame cropped to its lit pixels.
The pixels come from the display model's RAM, independently of the console
text. Use `bin/cvmlab show ssd1306` for a single display example and
`bin/cvmlab run emc2101` for the original byte-register example.

## Change a reading in the debugger

In `bin/cvmlab debug thermometer`, enter these lines at the prompt.

```text
controls
break thermometer.c:60
c
control 0x48 temperature16 496
delete #1
c
display
restart
c
```

The breakpoint stops before the first sample. The first line changes to
`31 C`. Later trace entries override interactive changes. Restart restores
the original configuration and reapplies time-zero entries. Use `devices`,
`events`, `locals` and `screen` to inspect a paused guest. The sidebar
shows device state, clock and pending events when space permits. Use
`display` at a stop to inspect the visible pixels or `q` to leave.

`controls` lists the address, name, current value, unit and bounds.
`control ADDRESS NAME VALUE` changes a value without issuing a bus read.
All attached models have `online` and `timeout` boolean controls. A timeout
is an injected status, never a real delay. Try `control 0x48 online 0` or
`control 0x48 timeout 1`. Use 1 and 0 respectively to restore service.
The original `temperature N` shortcut still works.

## Direct tool workflow

```sh
bin/cvmcc -g examples/simulation/thermometer.c -lperipherals -lfixed -o build/thermometer.cvm
bin/cvm --target sim-pico2 --tmp102 23 --ssd1306=0x3d --replay examples/simulation/thermometer.trace --capture build/thermometer.pbm build/thermometer.cvm
bin/cvmdbg --tui --target sim-pico2 --tmp102 23 --ssd1306=0x3d --replay examples/simulation/thermometer.trace build/thermometer.cvm
```

Use a new, separate output file for `--capture`. The runner writes a binary
PBM image just before every guest delay and one on successful halt.
Each frame has header `P4`, dimensions 128 by 64 and 1,024 raster bytes
with the leftmost pixel in the high bit. Set bits denote lit pixels.
The thermometer sequence occupies 5,170 bytes. Some image viewers show
only the first image. Use `--budget` with unbounded examples to limit
runtime and capture growth.

## Trace files

One entry per line, in nondecreasing decimal milliseconds. Use spaces or
tabs, blank lines and whole-line comments starting with `#`. Use decimal
or hexadecimal addresses and masks. A control value is signed decimal.
The simulator validates the entire trace before starting. The limit is
256 changes, each line under 256 bytes including its newline.

```text
# ms  address  control      value
0     0x48     temperature16  304
100   0x48     timeout      1
200   0x48     timeout      0
200   gpio     0x20
250   event    1 2 65
```

`gpio` replaces the input word. `event` posts kind, source and value using
the scheduled timestamp. Normal queue overflow rules apply. A delay or
debugger `advance` consumes every crossed change in file order. A trace
runs once per restart, even across clock wrap. Time advances only on
explicit delays or debugger commands. No bus timing or CPU cycles are
emulated.

## Offline projects and catalog

Copy [thermometer.json](../examples/simulation/thermometer.json), its C file and
trace into a directory of your own. Try `bin/cvmlab check path/to/thermometer.json`
and replace `check` with `run`, `show` or `debug`. Each action rebuilds in
a fresh directory and verifies the image with its selected services.
`check` stops before guest execution. Use trusted C sources, just as when
invoking the compiler directly.

Schema 1 uses the following required keys.

| Key | Meaning |
| --- | --- |
| `schema` | Integer 1 |
| `board` | `vm` for Desktop VM or a [local simulator profile](hal.md#board-profiles) |
| `source`, `trace` | One relative C source and a relative trace file, or null for no trace |
| `devices` | Object mapping catalog IDs to exact supported version strings |
| `requires` | Array of required HAL service names |
| `pins` | Additional exclusive virtual line numbers, 0 through 31 |

Optional `oled_address` accepts 60 (0x3c) or 61 (0x3d) with an SSD1306.
It selects the simulator address and defines `CVM_OLED_ADDRESS` for guest
code. The thermometer sets 61. Projects omitting the field keep the
legacy simulator address 0x3c. The supplied display and thermometer
starters select 0x3d explicitly. The optional `build_type` field accepts `Debug` (default) and `Release`.
For a [Desktop VM project](studio.md#desktop-vm-projects), use empty
device, service and pin collections with a null trace.
The optional [Studio build settings](studio.md#work-outside-the-example-picker)
add multi-file builds, search directories, libraries and flags to this schema.
Both launchers use the same project reader and honor [local settings](studio.md#configuration-locations).

The launcher rejects duplicate fields, unknown models, incompatible
versions, invalid addresses, missing services, overlapping declared lines
and paths escaping the project. The Feather profile reserves GP2, GP3 and
GP7. Pico 2 reserves GP4, GP5 and GP25. Other profiles reserve their mapped LED and button lines. This is a
logical resource check. Electrical compatibility still needs hardware review.

Use `--catalog DIR` to validate an alternate SDK data tree with `libraries/`,
`include/` and `examples/`. Model names resolve through the launcher's
allowlist. Metadata cannot supply executable commands. A new model needs
registration in C, the launcher model table, installation rules and tests.
See [how to add a peripheral](peripherals.md#add-a-peripheral). Installed
catalog entries and examples live under `share/cvm/`.

## Display contract

Try the [graphics examples in C and BASIC](graphics.md) for a complete buffered frame or sample readings.

The [SSD1306 model](../src/sim/ssd1306.c) accepts `0x3c` or `0x3d` and uses
eight pages of 128 columns. Each data byte represents eight vertical
pixels, least significant bit first. A command packet starts with control
byte 0 and a data packet with `0x40`. The model supports page selection
(`b0`–`b7`), low and high column commands, normal and inverse modes and
display off/on. A data write wraps within its page. Unsupported commands
report a rejected transfer. Reset blanks and clears the panel.

The [guest library](../include/displays/ssd1306.h) provides `oled_begin(address)`
to initialize and clear a 128 × 64 charge-pump display in page mode.
`oled_page` writes to the selected address. The original `oled_enable()`
selects 0x3c and assumes a configured display.
It implements a subset of the [controller data sheet](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf).
Actual module wiring, reset, charge pump, addressing and panel initialization
still require validation. Use the display and sensor as examples of the
interfaces while the early peripheral list remains open.

### Board state after execution

Use `cvm --target sim-pico2 --snapshot board.state program.cvm` to save
final board state after a successful board run. Choose a separate output
file. Studio reads the same ASCII records as the debugger, each prefixed
with byte 0x1e and terminated by LF. They contain device inputs, LED state,
clock in milliseconds, pending event count, output mask and optional OLED
pixels. Use `--capture` for a sequence of PBM frames.

## Real-time delays

The default clock advances without sleeping. For a demonstration, run
`bin/cvm --target sim-pico2 --real-time --snapshot build/board.state build/blink.cvm`
after [building BASIC Blink](basic.md). At each positive guest delay the
runner writes the current board state if a snapshot was requested, waits
for the requested milliseconds, then advances the virtual clock as usual.
Successful completion still writes the final snapshot. Studio samples the
temporary file about 30 times a second. A guest with no delays runs at
normal VM speed. Scheduling and I/O add overhead, so use virtual time for
tests and benchmarks. This flag applies to simulated Run only. It cannot
be used for verification, resource inspection, profiling or desktop execution.

## ESP32-P4 simulator

Choose **ESP32-P4 (Simulator)** for a C or BASIC project or standalone
file. For a ready-made exercise use **New project → Copy an example**,
select C or BASIC and choose **ESP32-P4 simulator check** in that language.
The example supplies its own target. Run prints `LED on`, `released`
and `25`. In Debug, pause before the button read and set input bit 0
high in **View → Simulator → GPIO input pins…**. Continue to see `pressed`.

The virtual LED uses output bit 1 and the active-high button uses input
bit 0. These numbers belong to the simulation only. Never use them as
wiring instructions. The simulator runs portable CVM bytecode with the
shared console, clock, debugger and peripheral models. It does not model
the chip's instruction timing, physical pins, boot ROM, PSRAM, Ethernet
or parallel cores. Interactive and USB deployment retain their existing
targets. There is no ESP32-P4 firmware in this release.

Run the same check from the repository root after building the tools.
The replay changes the input exactly when the 25 ms delay completes.

```sh
bin/cvmcc -g examples/simulation/esp32p4.c -lguest -o build/p4.cvm
bin/cvmcc -g examples/simulation/esp32p4.bas -lguest -o build/p4basic.cvm
echo '25 gpio 1' > build/p4.trace
bin/cvm --target sim-esp32p4 --replay build/p4.trace build/p4.cvm
bin/cvm --target sim-esp32p4 --replay build/p4.trace build/p4basic.cvm
bin/cvmdbg --target sim-esp32p4 build/p4.cvm
```

At the debugger prompt, `devices` identifies the profile, LED and button.
Use `c` to continue. Elapsed time here measures the guest clock only.

### Before connecting a physical board

Record the vendor, exact product and PCB revision. Identify the programming
connector and recovery procedure from that board's documentation. Start
with a single board and identify the new serial port by comparing the
device list before and after connection. Save the factory boot log and
confirm the recovery image or backup procedure before writing flash.
Verify each board independently. A Pico 2 UF2 cannot boot an ESP32-P4.

See Espressif's [ESP32-P4 serial connection guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/get-started/establish-serial-connection.html).

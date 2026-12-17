# Peripheral drivers and simulator extensions

A peripheral has two implementations with different jobs. A **guest driver**
knows the device protocol and runs inside CVM. A **simulator model** answers
bus transactions on the desktop. On a board, a native HAL driver sends
those transactions to the physical part. The guest has no simulation switch.

## Pico 2 thermometer

Run `bin/cvmlab run tmp102` for just the [sensor](../examples/peripherals/tmp102.c)
or `bin/cvmlab show thermometer` for the [complete project](simulation.md).
The [guest driver](../libraries/tmp102/tmp102.c) uses `CVM_I2C_RECEIVE`
to read two bytes from register zero at seven-bit address `0x48`.
The [TI TMP102 data sheet](https://www.ti.com/lit/ds/symlink/tmp102.pdf)
specifies a signed, left-aligned 12-bit sample in normal mode, high byte first.

`tmp102_sample(&value)` returns an I²C status. On success the integer
`value` counts sixteenths of a degree Celsius. One count is 0.0625 °C.
The driver leaves the previous value untouched on a transfer failure,
short read or extended-mode sample. The example converts the fractional
part to decimal using integer arithmetic. Resolution and accuracy differ.

The [model](../src/sim/tmp102.c) implements the read-only temperature
register. It omits configuration, ALERT, extended mode and conversion
timing. Use `--tmp102 23` to start at 23 °C, or attach it from C with
`cvm_sim_tmp102_attach(&bus, &sensor, 23 * 16)`. The `temperature16`
control accepts −640 through 2000 (−40 to 125 °C). Restart restores
the initial sample before replaying time-zero inputs.

## Original EMC2101 example

After a normal native build, run these commands from the repository root.

```sh
bin/cvmcc -g examples/peripherals/temperature.c -lperipherals -o build/temperature.cvm
bin/cvm --target sim-feather --emc2101 23 build/temperature.cvm
bin/cvmdbg --target sim-feather --emc2101 23 build/temperature.cvm
```

The runner prints `23 C`. At the debugger prompt enter the following commands.

```text
devices
temperature -5
continue
restart
continue
quit
```

The first run prints `-5 C`. Restart restores the configured input, so the
second prints `23 C`. The input accepts integer Celsius values from −64 to
127 inclusive. Change it while paused before the guest reads the sample.
Any local simulator profile can attach the sensor. Without `--emc2101` the
address is empty. The default `vm` target has no bus.

The [example](../examples/peripherals/temperature.c) links against the
installed guest archive `lib/libperipherals.cva`. To step into the driver
itself, compile its source with debug information alongside the example.

```sh
bin/cvmcc -g examples/peripherals/temperature.c libraries/emc2101/emc2101.c -o build/sensor.cvm
bin/cvmdbg --target sim-feather --emc2101 17 build/sensor.cvm
```

Try `break emc2101_temperature`, `c`, `temperature 9` and `c`.

## Reference device

The first driver reads the internal temperature of the
[Adafruit EMC2101 breakout](https://learn.adafruit.com/emc2101-fan-controller-and-temperature-sensor).
The original example uses one-byte register calls. The [simulation lab](simulation.md) also exercises recoverable block transfers.
Consult the [device data sheet](https://docs.rs-online.com/7e3c/A700000013416744.pdf)
for the temperature encoding and the [Adafruit register definitions](https://github.com/adafruit/Adafruit_EMC2101/blob/master/Adafruit_EMC2101.h)
for part IDs. For future hardware testing use the Feather's
[STEMMA QT connection](embedded.md#alternate-feather-rp2350-wiring) on I²C1, SDA GP2 and
SCL GP3. The physical driver path remains unverified.

| Operation | Guest request at 7-bit address `0x4c` | Model |
| --- | --- | --- |
| `emc2101_identify()` | Read product ID at `0xfd`. Accept `0x16` or `0x28`. | Returns `0x16`. |
| `emc2101_temperature()` | Read `0x00` as signed whole degrees Celsius. | Returns the latest injected sample as an eight-bit two's complement value. |

The model has no conversion delay, external diode, tachometer or fan
control. Other registers and writes fail. A readable but unexpected ID
returns zero from identification. An absent address or failed transaction
traps with `native call failed` under the existing HAL. A service availability
query reports bus support only. Do not scan arbitrary addresses with trapping
reads. Use `emc2101_sample(&degrees)` for a recoverable read. It leaves the supplied integer unchanged on failure.

## Layer boundaries

| Layer | Responsibility | Example |
| --- | --- | --- |
| Application | Decide what to do with a measurement. | [temperature.c](../examples/peripherals/temperature.c) |
| Guest library | Interpret registers, units and device IDs in the supported C89 subset. | [driver](../libraries/emc2101/emc2101.c), [public header](../include/sensors/emc2101.h) |
| HAL | Translate guest native calls to the bound bus. | [guest I²C API](../include/hal/i2c.h), [host adapter](../src/hal/i2c.c) |
| Simulation | Route by address and hold a separate device state per session. | [bus](../src/sim/i2c.c), [sensor](../src/sim/emc2101.c) |
| Board support | Choose pin mapping, console and available services. | [Linux profiles](../platform/linux/sim/sim.c) |
| Tools | Choose attachments, inject inputs and inspect state while paused. | [debugger](debugger.md#simulated-devices) |

No new VM opcodes or native service numbers are needed. The existing
256-byte register bank at `0x50` is also a model on this bus. The debugger
command `i2c reg [count]` still inspects that bank only. `devices` enumerates
models without reading registers that might have side effects.

## Native simulator API

Include `<cvm/sim/i2c.h>` in an installed host application. Link the native
`libcvm_sim.a` and `libcvm_hal.a` libraries. The guest compiler uses its own
headers and archive. The following complete host example sets up a HAL
and reads one sample through its bus driver.

```c
#include <cvm/sim/emc2101.h>

int main(void) {
  CvmHal hal;
  CvmSimBus bus;
  CvmSimEmc2101 sensor;
  unsigned char sample;

  cvm_hal_init(&hal);
  cvm_sim_bus_init(&bus);
  if (cvm_sim_emc2101_init(&sensor, 23) ||
      cvm_sim_emc2101_attach(&bus, &sensor))
    return 1;
  cvm_hal_i2c(&hal, &bus.driver);
  if (hal.i2c->read(hal.i2c->context, 0x4c, 0, &sample))
    return 1;
  return sample != 23;
}
```

For guest execution pass `&hal.host` to `cvm_run_host` or `cvm_start_host`.
See the [extension header](../src/sim/i2c.h) and the independent
[write-only test device](../tests/peripherals/bus.c).

- Initialize one bus per VM. Keep the bus at a stable address because
  its HAL driver points back to it. The simulator allocates no heap memory.
- Fill a `CvmSimDevice` with a nonempty name, context, at least one of
  `read` and `write`, and an optional `reset`. A successful read must fill
  its output byte. Return zero on success and nonzero on failure.
- Attach at an unshifted address from `0x08` through `0x77`. A collision
  leaves the original mapping in place. Registers range from 0 through 255.
  The dispatcher checks the full guest words before narrowing them.
- Keep the descriptor, name and context alive until detached. Use separate
  mutable contexts for independent devices. Initialize state before attaching.
  `cvm_sim_find` returns a borrowed descriptor or NULL.
- Change mappings and injected inputs only while stopped. Callbacks run
  synchronously. Avoid blocking, recursive VM execution and bus mutation
  inside a callback. There is no internal locking.
- `cvm_sim_bus_reset` visits populated addresses in ascending order and
  invokes each registered reset hook. Detaching removes the mapping without
  freeing storage. The owner handles cleanup.

## Add a peripheral

1. Specify the required bus operations, register subset, input units and
   error behavior. Keep electrical wiring out of guest C. Use explicit
   addresses or per-device state if multiple instances are supported.
2. Add a target header under `include/` and a driver under `libraries/<id>/`.
   Build it into the archive with [scripts/peripheral-library](../scripts/peripheral-library).
   Add the sources and headers to both build systems' dependency lists.
3. Add a native C89 model with bounded, deterministic state. Register it
   in the host's simulator setup and add configuration to both tools if
   users need to select it. The current API uses compiled-in callbacks.
4. Include a [device description](../libraries/emc2101/device.json), wiring
   instructions, an example and small tests. Check collision handling,
   reset, isolated sessions, invalid inputs and normal guest output.
   Run `build check` in the project shell and filter with `ctest -L peripheral`.
5. Compare the same guest image against real hardware before claiming
   hardware support. Record board revision, firmware and observed behavior.

The [offline catalog](simulation.md#offline-projects-and-catalog) validates
the schema 1 JSON files. Register each supported model and version in
[the project reader](../src/cvmproject.py). Raw runner commands remain independent of Python.

## Recoverable transfers

Bind the bus with `cvm_hal_i2c`, then call
`cvm_hal_transfers(&hal, &vm, cvm_sim_transfer)` for that same VM. Rebuild
native HAL consumers against the expanded structures. The guest HAL
version remains 1.0. Negotiate the optional services using
`hal_available(CVM_I2C_RECEIVE, CVM_DEFAULT_DEVICE)` and likewise for
`CVM_I2C_SEND`. An unbound native call still traps. Preflight checks every
referenced service, even on an untaken path.

```c
unsigned char sample;
unsigned int result = i2c_receive(0x4c, 0, &sample, 1);
```

Both calls take address, register or control byte, guest buffer and byte
count (1–128). `i2c_status(result)` extracts the low byte and
`i2c_count(result)` the completed prefix length. Inspect both after errors.
A receive changes only that prefix. Sending may already have changed the
device. Never assume a failed transfer can be retried without side effects.

| Status | Meaning |
| --- | --- |
| `CVM_I2C_OK` | All bytes transferred |
| `CVM_I2C_UNAVAILABLE` | Transfer service bound without a bus or transfer callback |
| `CVM_I2C_ABSENT` | No model or offline |
| `CVM_I2C_REJECTED` | Unsupported operation, register or command |
| `CVM_I2C_TIMEOUT` | Device timeout |
| `CVM_I2C_RANGE` | Invalid address, register, length or guest RAM range |

The HAL validates guest memory before calling a driver and uses a bounded
128-byte staging buffer. Basic register devices advance the register number
without wrapping. Stream devices install an address-specific transfer
callback in the bus options. See the [OLED example](../src/sim/ssd1306.c).

Use `cvm_sim_control` to enumerate inputs from index zero until failure.
The returned descriptor contains a name, unit, inclusive limits and current
integer value. Boolean values use 0 or 1. `cvm_sim_set` checks bounds and
dispatches a named edit. Control metadata must outlive the attachment.
Getters must be side-effect-free. Reset restores initial values, connection
and timeout state before applying replay inputs.

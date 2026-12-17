# Native calls and memory-mapped I/O

A guest program can use a named C function for a device operation or a
volatile pointer for a register access. The host supplies the implementation
of each operation and decides which addresses exist. The compiler still
produces portable VM bytecode. Changing the host requires a matching device
interface on the new platform.

## Run a simulated peripheral

Build the [tools](user-guide.md#build-and-run) and try the
[GPIO example](../examples/vm/gpio.c).

```sh
bin/cvmcc examples/vm/gpio.c -o build/gpio.cvm
bin/cvm --target sim build/gpio.cvm
bin/cvm --target=sim --profile build/gpio.cvm
bin/cvmdbg --target sim build/gpio.cvm
```

A successful run returns zero. The profile reports three NATIVE calls.
At the debugger prompt, enter these commands.

```text
gpio 0x42
watch 0x40020014 4
continue
continue
continue
devices
continue
quit
```

The first stop shows `gpio_set(LED_GREEN)` writing 0x20. The next stop
shows `GPIO_OUTPUT |= 1` changing the value to 0x21. The third stop shows
`gpio_clear(LED_GREEN)` leaving 0x01. Both paths use the same simulated
output latch. Input remains 0x42 until changed or restarted.

Both runners accept `--target NAME` and `--target=NAME` before the image.

| Target | Behavior |
| --- | --- |
| `vm` (default) | Standard VM and console I/O. Peripheral calls and device addresses trap. |
| `sim` | Generic simulated peripherals with OUT5 and IN0. |
| `sim-f446re` | Simulated PA5 LED and active-low PC13 button. |
| `sim-pico2` | Simulated GP25 LED without a mapped button. |
| `sim-feather` | Simulated GP7 LED without a mapped button. |

Use [`--tmp102 C`](peripherals.md) for a TMP102 at 0x48 and
`--ssd1306=0x3d` for the first project's OLED. Bare `--ssd1306` preserves
the legacy 0x3c address. Use [`--emc2101 C`](peripherals.md) to attach a virtual sensor to any local
simulator profile at address 0x4c. The register bank at 0x50 stays available.

An unknown target gives a usage error. Running the GPIO image with the
default target traps on its first native call. An embedded application
selects its own bindings through the C API.

## Guest device interface

Include individual [guest headers](../include/hal/) for GPIO, timer, SPI,
UART or I²C. The older `gpio.h` and `cvm_io.h` include the corresponding
module headers. The [HAL guide](hal.md) covers driver registration and
console routing.

[The shared constants](../include/cvm_devices.h) define the service IDs
and virtual register addresses. [gpio.h](../include/gpio.h) and
[cvm_io.h](../include/cvm_io.h) provide C89 wrappers. Arguments are
unsigned 32-bit words. Device state starts at zero except for the released PC13 input on `sim-f446re` (0x2000).

| ID | Guest wrapper | Simulator behavior |
| ---: | --- | --- |
| 0 | `gpio_set(mask)` | Set the selected output bits. |
| 1 | `gpio_clear(mask)` | Clear the selected output bits. |
| 2 | `gpio_read()` | Read the independent GPIO input bits. |
| 3 | `uart_write(byte)` | Send the low byte through the UART driver and return that byte. The simulator writes to stdout. |
| 4 | `millis()` | Read virtual time in milliseconds. |
| 5 | `delay_ms(ms)` | Advance virtual time modulo 2³² without sleeping. The debugger can also advance this clock. |
| 6 | `spi_transfer(byte)` | Loop back the low byte. |
| 7 | `i2c_write(address, reg, byte)` | Write the low byte to one of 256 registers at device 0x50. |
| 8 | `i2c_read(address, reg)` | Return a register byte. An invalid device or register traps on read or write. |
| 9 | `hal_version()` | Return the HAL version. |
| 10 | `hal_available(service, device)` | Query a binding. |
| 12 | `event_poll(&event)` | Deliver one [queued event](hal.md#native-interrupts-and-guest-events) or return zero. |
| 13 | `gpio_toggle(device)` | Toggle a mapped output and return its logical level. |
| 14 | `gpio_get(device)` | Read a mapped logical input. |
| 15 | `i2c_receive(address, reg, dest, count)` | Receive a bounded prefix into guest RAM. |
| 16 | `i2c_send(address, reg, src, count)` | Send a bounded packet. |

See [transfer status](peripherals.md#recoverable-transfers) and the
[simulation lab](simulation.md) for scripted input and display capture.

See [virtual time](../examples/vm/virtual_time.c),
[SPI and UART](../examples/vm/spi_uart.c), [I²C](../examples/vm/i2c.c)
and [direct MMIO](../examples/vm/mmio.c) for independent examples.
The simulation models values and calls. It has no bus timing, automatic interrupt
generation or pin configuration.

The simulated input register at `0x40020010` is read-only. The output
register at `0x40020014` supports reads and writes. Both require aligned
four-byte operations. All other device addresses are unmapped. A whole
register update such as `GPIO_OUTPUT |= 1` uses separate read and write
operations. A board needing atomic updates can implement the mask functions
with its own hardware primitives.

## Adding a host

Use [cvm.h](../src/cvm.h) to supply a caller-owned `CvmHost`. This example
binds just ID 0 to an output latch. A guest using other IDs will trap.

```c
#include "cvm.h"

static int set_bits(void *ctx, const Word *args, Word *result) {
  Word *latch = ctx;
  *latch |= args[0];
  *result = *latch;
  return 0;
}

const char *run_guest(Cvm *vm, const unsigned char *image, size_t length,
                      Word *latch) {
  static const CvmNative functions[] = {{1, set_bits}};
  CvmHost host = {0};
  host.context = latch;
  host.natives = functions;
  host.native_count = 1;
  return cvm_run_host(vm, image, length, &host);
}
```

Use `cvm_run_profile_host(vm, image, length, profile, host)` for profiling
or `cvm_start_host(state, vm, image, length, host)` followed by `cvm_step`
for debugging. The original entry points pass a null host. Keep the host,
tables, callback context, VM and buffers alive throughout execution. Keep
the descriptors immutable and use separate mutable state per VM. Rebuild
embedders using the changed `CvmState` and `CvmProfile` layouts.

### Native calls

The CVM2 compiler intrinsic `__cvm_native(id, ...)` accepts a compile-time
integer ID and up to 128 scalar arguments. It returns one unsigned word.
The compiler evaluates the arguments before staging them with PUSH. NATIVE
checks the actual staged count against its encoded count and the selected
table entry's arity. Missing entries and null callbacks trap. IDs are
zero-based indices. Leave unimplemented slots null to keep other IDs stable.

The callback receives the host context, a borrowed read-only argument array
and a result pointer. Read only the declared number of words. Return zero
for success. The VM commits the result and consumes the pending arguments
only on success. CVM_NATIVE_HALT ends execution with the returned word as the guest result.
Other nonzero callback statuses trap. External effects cannot
be undone. A guest pointer is a numeric address. For a guest buffer, check
that its offset is nonzero and within RAM and its length fits in
`memory_size - offset` before forming a pointer into the host's VM buffer.

### Device regions

Set `host.regions` and `host.region_count` to a sorted array of
`CvmRegion` entries with inclusive first and last byte addresses.
Initialization rejects reversed, overlapping and RAM-backed regions.
Each direction has an optional callback. The VM supplies the context,
absolute guest address, width in bytes and either a read result pointer
or write value. Return zero for success. A null callback or callback
failure denies that direction.

Only scalar LOAD and STORE can reach these callbacks. Both CVM1 and CVM2
support this path. The VM checks natural alignment and requires the entire
1, 2 or 4 byte access to fit in one region. It masks writes and zero-extends
reads to match the width. RAM retains its unaligned access behavior.
COPY, FILL and PUTS remain confined to linear memory.

Use the [hosted implementation](../platform/linux/sim/sim.c) as a reference. Board code
should explicitly translate allowed addresses into device operations and
validate widths, values and permissions before touching hardware. Keep
vendor headers in the board implementation. The core never converts a
guest address into a physical pointer. As with other VM programs, run
trusted code and expose only the devices it needs.

## Hosted runtime services

The hosted adapter reserves 17 for [stream operations](libc.md#desktop-files),
18 for guest termination (one status argument), and 19 for time (one
selector, zero for Unix seconds and one for clock milliseconds).
CVM_NATIVE_HALT is a callback status used by service 18. The normal runner,
profiler and debugger finish the guest and retain its result without calling
the host process exit function. Custom host tables should reserve this
status for intentional termination.

To expose another native C library, compile a typed adapter for each host.
Assign a service ID and arity, translate guest words, bounds-check buffer
ranges and pass opaque handle indices for resources. Never cast a guest
word directly to a host address. A shared library loader would also need
signature metadata, calling convention support, ownership rules and a trust
policy. Loading native code gives that code the host process's privileges.

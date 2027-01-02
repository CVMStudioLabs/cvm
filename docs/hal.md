# Hardware abstraction layer for CVM

**Phase 5 is implemented.** The optional C89 library provides console
adapters, peripheral drivers, [board profiles](#board-profiles) and capability
queries. [Event polling](#native-interrupts-and-guest-events) supports native
producers and debugger injection. Physical drivers remain future work.
Heap support is undecided.

## Try two console routes

Build with [Make or CMake](user-guide.md#build-and-run). Run the same
[echo image](../examples/hal/console.c) with each route.

```sh
bin/cvmcc examples/hal/console.c -o build/console.cvm
printf 'PC console\n' | bin/cvm --console stdio build/console.cvm
printf 'UART console\n' | bin/cvm --target sim --console uart build/console.cvm
```

Both runners accept `--console NAME` and `--console=NAME`. The default
`stdio` connects the guest console to the host's byte streams. The `uart`
route requires a simulator profile and passes bytes through the simulated UART.
On Linux that UART uses the same terminal streams. No physical serial
port is opened. Both routes preserve NUL, 0xff and line endings.

[The second example](../examples/hal/uart.c) writes one line through
`puts` and a second through raw UART service 3. The debugger keeps commands
separate from guest input on either route.

```sh
bin/cvmcc examples/hal/uart.c -o build/uart.cvm
bin/cvm --target sim build/uart.cvm
printf 'continue\nquit\n' > build/uart.dbg
printf 'echo\n' | bin/cvmdbg --target sim --console uart -x build/uart.dbg build/console.cvm
```

## Embed the library

Use `-Isrc` for the [host header](../src/hal/hal.h) and link the application
with `lib/libcvm_hal.a` and `lib/libcvm_core.a`. The HAL archive contains
separate objects for each peripheral, the console adapters and initialization.
Only referenced objects are linked. To build the core alone use
`make lib/libcvm_core.a` or `cmake --build build --target cvm_core` in an
existing CMake build. The [core embedding example](../tests/embedded.c)
continues to work without the HAL.

### Console only

The console adapters use the existing `Cvm` callback slots. They work with
both image formats and require no native service table.

| Adapter | Behavior |
| --- | --- |
| `cvm_console_attach(vm, &console)` | Copy the input, output and context fields of a custom `CvmConsole` into the VM. Pass NULL to detach. |
| `cvm_console_uart(vm, &uart)` | Attach the supplied UART's receive and transmit operations. Either direction may be absent. |
| `cvm_console_buffer(vm, &buffer)` | Consume a byte sequence and capture output in caller-owned storage. Input ends at `length`. Output fails at `capacity` without overwriting bytes. |

The buffer tracks `position` and `used` in bytes. Initialize them to zero
for a fresh session. Attaching a console replaces the previous route and
does not reset its buffers. No adapter adds a string terminator.

### Console and native drivers

This host function uses an existing VM with initialized memory, registers
and frames. It captures console output while sending raw UART writes to an
independent driver. To share the UART instead, replace the buffer attachment
with `cvm_console_uart(vm, uart)`.

```c
#include "hal/hal.h"

const char *run_devices(Cvm *vm, const unsigned char *image, size_t length,
                        CvmUart *uart, CvmBufferConsole *console) {
  CvmHal hal;
  cvm_hal_init(&hal);
  cvm_hal_uart(&hal, uart);
  cvm_console_buffer(vm, console);
  return cvm_run_host(vm, image, length, &hal.host);
}
```

Initialize each `CvmHal` in its final storage. Its host points back to that
instance and its own table. Do not copy or move an initialized instance.
Keep drivers, contexts and buffers alive while attached. A stepping session
also needs the HAL and its tables to remain valid while paused.

Register individual drivers with `cvm_hal_gpio`, `cvm_hal_uart`,
`cvm_hal_timer`, `cvm_hal_spi` or `cvm_hal_i2c`. Each driver has its own
context. A NULL driver clears that module's bindings. Missing operations
stay unbound. Attaching a UART console alone grants no native service.
Only change bindings between runs.

Device callbacks return zero on success and write requested results through
their output pointers. A nonzero result traps a native call. For a UART
console, a failed receive maps to EOF and a failed transmit maps to the
console error result. A blocking UART driver should wait for input when
its receive queue is temporarily empty. Console callbacks use the existing
VM convention described below.

A platform can additionally set `hal.host.regions` and
`hal.host.region_count` for [checked MMIO](host-interface.md#device-regions).
The region callbacks receive the `CvmHal` pointer. See the
[Linux simulator](../platform/linux/sim/sim.c) for how native calls and
register accesses share one GPIO state.

## Responsibilities

| Layer | Responsibility |
| --- | --- |
| Guest headers in `include/hal/` | Expose typed C89 functions. Board names live in `cvm_devices.h`. |
| VM core in `lib/libcvm_core.a` | Execute bytecode, check VM operands and dispatch explicitly bound services. |
| Optional HAL in `lib/libcvm_hal.a` | Adapt guest words to typed device operations, check arguments and report status. |
| Board support package (BSP) | Resolve logical names, choose console routing and provide per-instance driver contexts. |
| Platform drivers | Own initialization, physical registers, interrupts and synchronization. Linux drivers own simulated state. |

The [host interface](host-interface.md)
provides native calls and checked memory-mapped I/O (MMIO). The HAL builds on
that interface. The core has no dependency on the HAL, vendor headers, an OS
or dynamic allocation. A host can supply only the modules its application uses.

Keep generic adapters in `src/hal/`, simulation in `platform/linux/sim/` and
board mappings in board-specific directories. The proposed first port puts
shared chip drivers in `platform/rp2350/` and wiring in its `feather/` directory.
See the [reference pin assignments](embedded.md#board-connections). Each device instance
pairs a read-only operations table with a context pointer. Mutable state,
queues and device permissions belong to a VM instance. Sharing a physical
device requires explicit coordination by the host.

## Console as a device

A guest can use `getchar`, `putchar` and `puts` without knowing the transport.
Keep the existing IN, OUT and PUTS instructions and the
[byte callbacks](vm.md#embedding-the-vm). A console adapter implements those
callbacks. A board can route them through a UART or install an independent
driver. An application using only the existing callbacks needs no HAL library.

| Host configuration | Console input | Console output |
| --- | --- | --- |
| PC terminal | Standard input | Standard output |
| PC test harness | Scripted bytes | Captured byte buffer |
| STM32 with a serial console | UART receive buffer | UART transmit driver |
| Board with USB console | USB device driver | USB device driver |

Preserve the byte callback contract. Input yields 0–255 or a negative result
for EOF. Output accepts one byte and returns a nonnegative result on success.
Keep newline translation in the console driver if the terminal needs it.
A raw UART service must preserve binary data, including zero bytes.

An empty receive queue can become readable later. Use a readiness event or
a separate nonblocking operation for that case. Reserve EOF for the end of
input. A board must define how a blocking read yields or waits. Debugger
commands and guest bytes need separate streams. If a board shares a UART,
the BSP must supply framing and ownership rules before enabling both uses.

## Device identity and service numbers

A service number identifies an operation. A logical device ID identifies
its destination. Use `gpio_toggle(CVM_LED_USER)` for the mapped LED.
The older name `CVM_LED_GREEN` still refers to logical device 1.
The older `gpio_set(LED_GREEN)` always writes mask 0x20, even on a board
where the LED is wired to another bit.

The following service assignments are implemented. Each argument and result is
one 32-bit word. Existing GPIO masks retain their meaning. A logical LED ID
must never silently replace a mask in an existing call.

| Native ID | Operation | Arguments |
| ---: | --- | --- |
| 0 | GPIO set | mask |
| 1 | GPIO clear | mask |
| 2 | GPIO input | none |
| 3 | UART byte output | byte |
| 4 | Millisecond clock | none |
| 5 | Delay | milliseconds |
| 6 | SPI transfer | byte |
| 7 | I²C register write | address, register, byte |
| 8 | I²C register read | address, register |
| 9 | HAL version | none, returns 0x00010000 for 1.0 |
| 10 | Capability query | service ID, device ID |
| 12 | Event poll | guest RAM offset, returns 1 on delivery or 0 when empty |
| 13 | Logical GPIO toggle | device ID, returns new logical level |
| 14 | Logical GPIO read | device ID, returns logical input level |
| 15 | I²C receive | address, register, RAM offset, count |
| 16 | I²C send | address, register, RAM offset, count |
| 23 | Fixed-point arithmetic | operation, a, b, factor, scale, mode, status address |
| 24 | Fixed-point math and vectors | operation, five argument slots, mode, status address |

See [fixed-point acceleration](fixed.md#native-acceleration) for argument
layouts, binding and runtime compatibility. Both services use integer math.

See [recoverable transfers](peripherals.md#recoverable-transfers) for the
two optional services and their packed status and byte count.

ID 11 is reserved for console readiness.
Guests using discovery need a host with services 9 and 10. Calling
`hal_version()` on the default `vm` target traps.

## Board profiles

Compile [board.c](../examples/hal/board.c) once and select the wiring at launch.

```sh
bin/cvmcc examples/hal/board.c -o build/board.cvm
bin/cvm --target sim-f446re build/board.cvm
bin/cvm --target sim-pico2 build/board.cvm
bin/cvmdbg --target sim-f446re build/board.cvm
```

| Profile | User LED | User button | Example output after LED on |
| --- | --- | --- | --- |
| `sim` | OUT5 | IN0, active high | button released |
| `sim-f446re` | PA5 | PC13, active low | button released |
| `sim-pico2` | GP25 | unmapped | no button |
| `sim-feather` | GP7 (red) | unmapped | no button |
| `sim-esp32p4` | virtual OUT1 | virtual IN0, active high | button released |

See the [reference wiring](embedded.md#board-connections) and
[peripheral model API](peripherals.md) for optional I²C devices.

The F446RE mapping follows the [Nucleo manual](https://www.st.com/resource/en/user_manual/dm00105823.pdf)
and [Zephyr board definition](https://github.com/zephyrproject-rtos/zephyr/blob/main/boards/st/nucleo_f446re/nucleo_f446re.dts).
GP25 follows the [Pico 2 datasheet, page 9](https://pip-assets.raspberrypi.com/categories/1005-raspberry-pi-pico-2/documents/RP-008299-DS-1-pico-2-datasheet.pdf?disposition=inline#page=9).
These profiles simulate wiring with one virtual input word and one output
word. They do not emulate MCU register layouts or timing.

In the F446RE debugger, enter `devices`, then `gpio 0` to drive all inputs
low and press the button. Enter `watch 0x40020014 4` and `continue` to see
bit 5 change. A second `continue` prints the button state. On `restart`,
the LED goes off and input returns to 0x2000 (button released).

### Discovering a device

Include `<hal/board.h>`. Check the upper 16 bits of `hal_version()` for the
major version. Use `hal_available(service, CVM_DEFAULT_DEVICE)` for ordinary
services. For a mapped operation, query the exact pair, for example
`hal_available(CVM_GPIO_GET, CVM_BUTTON_USER)`. Unknown pairs return zero.
Calling an unavailable operation directly traps. Logical levels are 1 for
on or pressed and 0 for off or released.

### Embedding a board

After `cvm_hal_init(&hal)`, call `cvm_hal_board(&hal, &board)`. Each
`CvmPin` specifies a nonzero device ID, service, driver line and active-low
flag. The driver receives its context and line, writes the physical level
through the result pointer and returns zero on success. The HAL applies
polarity. Simulator lines are bit positions 0 through 31.

Registration returns nonzero for missing pin storage, duplicate pairs,
invalid IDs or operations, or missing callbacks. Failure preserves the
previous map. Pass NULL to detach. Keep the board, pin table and context
alive while attached. Share immutable maps and give each VM its own driver
state. Rebuild embedders because the size of `CvmHal` changed.

Define new IDs alongside their signatures and tests as modules are added.
Future modules may include system control, ADC, DAC, PWM, storage,
watchdog and debug transport. MMIO remains an optional
path for guests that depend on a specific register map. Expose only selected
ranges and validate access widths and permissions in the host.

Use normal return values for expected conditions such as an empty queue.
Reserve VM traps for invalid calls, invalid buffers, denied access and
callback failures. Document each service's result and failure behavior.

## Native interrupts and guest events

A native driver captures peripheral state and acknowledges the interrupt
in the order required by the device. It calls `cvm_event_post` and returns.
The guest decides when to poll. Interrupt handlers never enter the VM.
For example, a UART can retain bytes in its receive buffer and post a
single readable event.

### Guest API

Include [hal/events.h](../include/hal/events.h). On a host with discovery,
check `hal_available(CVM_EVENT_POLL, CVM_DEFAULT_DEVICE)` before using an
optional queue. Each call to `event_poll(&event)` returns 1 and removes the
oldest record, or returns 0 and leaves the destination untouched if empty.
An invalid destination traps even on an empty queue. The entire 16-byte
range must fit in ordinary guest RAM at a nonzero offset. The HAL validates
it before removing anything and permits unaligned buffers.

The record consists of four little-endian 32-bit words. The driver and guest
agree on the meaning of `kind` and `value`. The `source` is a logical device
ID. The final field, `timestamp_ms`, records the time at capture modulo 2³².
The HAL serializes each word explicitly. Host padding and pointers never
enter guest memory.

Try the [guest example](../examples/hal/events.c) with the
[debugger walkthrough](debugger.md#inject-and-inspect-events). All simulator
profiles provide a 16-record queue. The plain `vm` target has no HAL.

### Host setup

Use [hal.h](../src/hal/hal.h) with one initialized HAL and VM per session.
Rebuild applications embedding `CvmHal` because its layout changed.

```c
static CvmEventQueue queue;
static CvmEvent storage[16];

static int attach_events(CvmHal *hal, Cvm *vm, const CvmCritical *hooks) {
  if (cvm_events_init(&queue, storage, 16, hooks))
    return -1;
  return cvm_hal_events(hal, vm, &queue);
}

static int post_button(Word value, Word now) {
  CvmEvent event;
  event.kind = 1;
  event.source = CVM_BUTTON_USER;
  event.value = value;
  event.timestamp_ms = now;
  return cvm_event_post(&queue, &event);
}
```

Initialize before enabling producers. Keep the queue, storage, hook context
and bound VM alive. Use this HAL only with the bound VM, whose RAM receives
the event. Passing `cvm_hal_events(hal, NULL, NULL)` disables polling.
Stop producers before releasing storage.

- Supply both `CvmCritical` callbacks when interrupts can overlap queue
  access. The enter callback returns a token for leave to restore the prior
  interrupt state. Both must be safe in every caller, including interrupt
  context. Use NULL only for serialized access. C89 `volatile` alone cannot
  provide mutual exclusion. The HAL writes guest RAM outside the critical
  section.
- Posting copies one record and returns 1. A full queue drops the incoming
  record, returns 0 and increments the loss count up to 0xffffffff. The
  queue uses caller-provided storage and requires no heap.
- `cvm_events_inspect(&queue, &lost, &oldest)` returns the pending count
  without consuming an event. Either output can be NULL. An empty queue
  leaves `oldest` unchanged. `cvm_events_reset(&queue)` discards pending
  records and clears the loss count.
- For a longer preview, `cvm_events_snapshot(&queue, &lost, out, capacity)`
  returns the **total** pending count and copies up to `capacity` records
  in FIFO order to a separate array. The capacity is in records. Use only
  the smaller of the return value and capacity when reading the copy.
  The copy holds one critical section, so keep previews short on hardware.
  The [debugger](debugger.md#stop-on-delivery) formats records after release.
- Native producers can keep posting while the debugger is paused. Delivery
  waits until the guest executes another poll. The simulator accepts explicit
  injections and advances time only on request.

## Heap support remains open

Keep the VM and HAL usable with entirely static storage. The console and
event queue must work with caller-provided buffers. A host's private
allocator is independent of any guest allocator.

If applications need `malloc` and `free`, first evaluate a guest library
using a fixed arena declared in guest static storage. This keeps returned
addresses in linear RAM and counts the arena against the existing memory
budget. It also increases the initial data size with the current image
format. Compare that cost with a separately reserved arena before settling
on an interface. Measure fragmentation, allocation latency and exhaustion
on representative programs. No heap service numbers are assigned.

## Delivery and verification

1. **Design (complete).** Review the boundaries, IDs and failure rules in this document.
2. **HAL and console (complete).** Build the optional library and migrate simulated
   devices. Test terminal and UART-backed consoles, EOF, binary bytes and
   output failures. Verify the standalone core still links without the HAL.
3. **BSP and discovery (complete).** Run one unchanged image with two different board
   mappings. Check capability queries, unavailable devices and isolation
   between two simultaneous VM instances. Select simulated boards at runtime.
4. **Events (complete).** Test FIFO order, overflow, invalid guest destinations, wraparound
   and deferred delivery after a debugger pause. Use deterministic injection.
5. **Debugger (complete).** Inspect devices and pending events without consuming input.
   Test scripted injection, watchpoints and separation of console streams.
6. **Pico 2 (in progress).** Bind the board drivers on Cortex-M33, measure
   RAM, flash and timing, and compare guest behavior with Linux.
7. **Portability (in progress).** Blink and USB debugging work on Hazard3 RISC-V.
   Retain STM32 as an independent MCU family for later testing. See the
   [port and tooling roadmap](roadmap.md).

Add small examples under `examples/hal/` and focused CTest cases under
`tests/hal/`. Keep hardware-dependent tests separate from the Linux suite.

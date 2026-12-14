# Hardware abstraction layer for CVM

**Phase 1 design.** The goal is to compile an application once and run the
same image on a PC, the [STM32 reference board](embedded.md) and eventually
a second architecture. This document defines the boundaries and proposes
the initial service assignments. It does not install drivers or add commands.

## Responsibilities

| Layer | Responsibility |
| --- | --- |
| Guest headers in `include/hal/` | Expose typed C89 functions and stable logical device names. |
| VM core in `lib/libcvm_core.a` | Execute bytecode, check VM operands and dispatch explicitly bound services. |
| Optional HAL in `lib/libcvm_hal.a` | Adapt guest words to typed device operations, check arguments and report status. |
| Board support package (BSP) | Resolve logical names, choose console routing and provide per-instance driver contexts. |
| Platform drivers | Own initialization, physical registers, interrupts and synchronization. Linux drivers own simulated state. |

The [host interface proposed in PR #1](https://github.com/embedded-vm/cvm/pull/1)
provides native calls and checked memory-mapped I/O (MMIO). The HAL builds on
that interface. The core has no dependency on the HAL, vendor headers, an OS
or dynamic allocation. A host can supply only the modules its application uses.

Keep generic adapters in `src/hal/`, simulation in `platform/linux/sim/` and
board mappings in directories such as `platform/stm32/nucleo-f446re/`.
Keep shared STM32 drivers separate from board wiring. Each device instance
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
its destination. For example, a future `gpio_toggle(LED_GREEN)` passes the
logical LED to the BSP. One board may have an active-low LED and another an
active-high LED on a different pin. The BSP translates both pin and polarity.
The simulator records the logical state. Physical pin numbers stay in board
code.

Preserve the following assignments from PR #1. Each argument and result is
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

Proposed additions for review before implementation follow. These are dense
indices so a small host can use a short table. An omitted operation has a
null entry or lies beyond the end of the table. Never renumber published
entries or reuse a retired ID.

| Proposed ID | Operation | Contract |
| ---: | --- | --- |
| 9 | HAL version | No arguments. Return major in the upper 16 bits and minor in the lower 16. Start at 1.0. |
| 10 | Capability query | Take a service ID and logical device ID. Return 1 when available and permitted, otherwise 0. |
| 11 | Console readiness | No arguments. Return 1 when a byte can be read immediately, otherwise 0. |
| 12 | Event poll | Take a guest buffer offset. Copy one event and return 1, or return 0 if empty. |
| 13 | Logical GPIO toggle | Take a logical device ID. Return the new logical output state. |

The first HAL-aware host must supply version and capability queries. A guest
that uses them requires that baseline. Older hosts can still run older
images. Keep service 3 usable independently of the console. For example,
a PC console may use stdin and stdout while a simulated UART feeds a test
fixture. Retain the existing simulator's UART routing by default.

Define new IDs alongside their signatures and tests as modules are added.
Candidate modules include system control, GPIO, UART, SPI, I²C, ADC, DAC,
PWM, timers, storage, watchdog and debug transport. MMIO remains an optional
path for guests that depend on a specific register map. Expose only selected
ranges and validate access widths and permissions in the host.

Use normal return values for expected conditions such as an empty queue.
Reserve VM traps for invalid calls, invalid buffers, denied access and
callback failures. Document each service's result and failure behavior.

## Interrupts and guest events

Native code owns the interrupt from entry through acknowledgment and return.
No interrupt handler calls `cvm_step`, re-enters the interpreter or runs a
guest callback.

1. The driver captures the peripheral state and acknowledges the interrupt
   in the order required by that device.
2. It hands a short event to a bounded, preallocated queue. A UART driver
   can retain bytes in its own receive ring and post a readable event.
3. The guest calls event poll at an instruction boundary. The HAL validates
   the destination in ordinary guest RAM before removing an event.
4. Guest code handles the event synchronously. A future callback dispatcher
   can build on polling once pause and resume behavior is specified.

Propose a 16-byte record containing four little-endian words in order
`kind`, `source`, `value`, `timestamp_ms`. The source is a logical device ID.
Serialize words explicitly so host padding and byte order cannot affect
the guest. No host pointers cross this boundary.

Start with FIFO delivery. On overflow, drop the newest event and increment
a saturating loss counter visible to the host and debugger. A queue of 16
records needs 256 bytes of payload plus metadata. The BSP supplies critical
sections or another synchronization mechanism for concurrent producers and
consumers. C89 `volatile` alone cannot synchronize queue updates. Keep
hardware priorities in the native driver. Guest-side priority scheduling
can follow if applications need it.

While the debugger is paused, native interrupts may continue to enqueue
events. Guest delivery waits for execution to resume. Simulation should
use the same queue for injected events and a controllable virtual clock.
A guest that never polls will not receive events in this first model.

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

1. **Design.** Review the boundaries, IDs and failure rules in this document.
2. **HAL and console.** Build the optional library and migrate simulated
   devices. Test terminal and UART-backed consoles, EOF, binary bytes and
   output failures. Verify the standalone core still links without the HAL.
3. **BSP and discovery.** Run one unchanged image with two different board
   mappings. Check capability queries, unavailable devices and isolation
   between two simultaneous VM instances. Select simulated boards at runtime.
4. **Events.** Test FIFO order, overflow, invalid guest destinations, wraparound
   and deferred delivery after a debugger pause. Use deterministic injection.
5. **Debugger.** Inspect devices and pending events without consuming input.
   Test scripted injection, watchpoints and separation of console streams.
6. **STM32.** Bind the reference board drivers, measure RAM, flash and timing,
   and compare guest-visible behavior with the Linux simulation.
7. **Portability.** Repeat with a second architecture using the same bytecode.

Add small examples under `examples/hal/` and focused CTest cases under
`tests/hal/`. Keep hardware-dependent tests separate from the Linux suite.

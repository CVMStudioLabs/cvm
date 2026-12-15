# Embedded reference platform

The **STM32 NUCLEO-F446RE** is the reference board for the first bare-metal
CVM port. Hardware work is deferred until a board is available. Development
and testing continue on Linux. The repository currently provides the portable
interpreter and a host embedding example. Board firmware and hardware
measurements are pending.

## Board selection

The [NUCLEO-F446RE](https://www.st.com/en/evaluation-tools/nucleo-f446re.html)
includes an ST-LINK programmer and debugger. Its
[STM32F446RE](https://www.st.com/resource/en/datasheet/stm32f446re.pdf)
has a Cortex-M4 with an FPU, a maximum clock of 180 MHz, 512 KiB of flash
and 128 KiB of main SRAM. This lets us debug the native interpreter from
the first board bring-up and measure how much memory remains for an application.

The [Raspberry Pi Pico 2](https://www.raspberrypi.com/products/raspberry-pi-pico-2/)
is a candidate for a second port. Its selectable Arm Cortex-M33 and RISC-V
Hazard3 cores would let us run the same guest image with two different
native builds of the interpreter.

## What runs where

- **Development host.** Run the compiler and linker on Linux to produce a
  CVM2 image. Keep this image identical when comparing different boards.
- **Portable VM.** Cross-compile [core.c](../src/core.c) as ANSI C89 with
  the target toolchain. The caller supplies storage through
  [Cvm](../src/cvm.h). The core requires no heap, filesystem or operating
  system. Keep vendor headers and peripheral drivers in the board code.
- **Board firmware (planned).** Initialize clocks and a UART, provide the
  byte I/O callbacks and call `cvm_run`. Link the image as a read-only byte
  array in flash, following the [embedding example](../tests/embedded.c).
  The interpreter fetches bytecode directly from the array and copies the
  initial guest data into SRAM. Check the linker map to confirm the image
  stays in flash.

The [embedding API](vm.md#embedding-the-vm) already supports byte input
and output. The [host interface](host-interface.md) supports native calls
and controlled memory-mapped I/O. Use `--target sim` on Linux to exercise
GPIO, UART, timers, SPI and I²C. The STM32 firmware still needs to supply
board-specific callbacks using the same IDs and virtual addresses. The
[HAL library](hal.md#embed-the-library) can attach a UART console and
register selected native drivers. Include the HAL instance and its driver
state in the board RAM budget when enabled.

ST-LINK can debug the native firmware. The hosted [VM debugger](debugger.md)
inspects guest instructions, registers and frames. Its optional stepping
API can pause between instructions. A serial connection to the board is
a later milestone. The ordinary `cvm_run` API runs until return or a trap.

## Initial SRAM budget

These are proposed buffer sizes for one VM instance. They leave room to
adjust the balance after profiling the application.

| Buffer | Capacity | SRAM |
| --- | ---: | ---: |
| Guest linear memory, including initial data and local stack | 32,768 bytes | 32 KiB |
| Registers, including pending arguments | 1,024 words | 4 KiB |
| Saved calls | 128 frames × 20 bytes | 2.5 KiB |
| **Total VM buffers** | | **38.5 KiB** |

This assumes `sizeof(Word) == 4` and `sizeof(Frame) == 20`. Verify both
with the target compiler. The remaining 89.5 KiB of main SRAM must also
cover the `Cvm` structure, native stack, interrupt handlers, driver buffers,
other firmware data and any profiling or debugging state.

## Check the budget on Linux

After building the tools and library, run these commands from the project
root. They build a separate hosted runner with the proposed capacities.

```sh
cc -std=c89 -pedantic-errors -O2 -DMEMORY=32768 -DMAX_REGS=1024 \
   -DCVM_FRAMES=128 -Isrc -Iplatform/linux/sim src/vm.c platform/linux/sim/sim.c \
   lib/libcvm_hal.a lib/libcvm_core.a -o bin/cvm-budget
bin/cvmcc -O2 benchmarks/recursion.c -o build/recursion-budget.cvm
bin/cvm-budget --profile build/recursion-budget.cvm
```

The expected shell exit status is 115, the low byte of 317811. The current
optimized guest peaks at 85 register words, 28 saved frames and zero bytes
of local stack. The guest's initial data still occupies linear memory.
This check exercises the VM limits on Linux. The hosted file loader and
profiler use additional memory.

## First hardware checks

1. Run the [counter example](../examples/counter) from flash. Verify
   `counter ok` over UART and a zero result. Repeat with one register and
   confirm a trap, as in the host embedding test.
2. Run the four [benchmark workloads](benchmarks.md) and check each full
   32-bit result. Measure cycles around the normal `cvm_run` call. Keep
   serial reporting outside the timed interval and profile separately.
3. Record the actual clock rate, compiler version and flags, image size,
   firmware flash and SRAM use, native stack peak and VM resource peaks.
   Compare the measurements with the proposed budget before adjusting it.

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

# CVM Studio design

CVM Studio is the proposed portable IDE. The first user should be able to
try a sensor example without purchasing hardware, then deploy the same
compiled application to a compatible board. The existing command-line
tools and [console debugger](debugger.md) are usable today. The [offline simulation lab](simulation.md) provides an initial
catalog, simulator and debug launcher. An integrated editor, graphical
catalog and physical deployment are planned.

## First project

1. Open the bundled [temperature example](peripherals.md#try-a-temperature-sensor).
   The project names its driver, board profile and expected sensor address.
2. Select **Simulate**. The IDE shows the Feather, a connected sensor, a
   temperature input and the program's console. Change the sample, set a
   breakpoint, inspect a local and rerun without a USB connection.
3. Select **Connect**. Show board identity, firmware, attached or declared
   devices, available services and memory limits. Explain mismatches before
   upload. A bus alone cannot confirm that a particular sensor is attached.
4. Select **Upload**. Confirm the board and image checksum, transfer the
   tested image and run it. Keep firmware updates separate from app uploads.
5. Select **Debug**. Reuse the local source and map against the matching
   remote image. Show the current target and distinguish virtual input
   controls from real measurements. Disable unavailable operations.

## Components and portability

| Component | Responsibility |
| --- | --- |
| CVM runtime | Execute bytecode with caller-owned buffers and explicitly bound services. |
| CVM SDK | Provide CLI tools, guest headers, libraries, examples, simulator models and debugging. |
| CVM Studio | Combine editing, builds, target selection, simulation and debugging using the same SDK. |

Keep these usable separately. Preserve plain C projects and reproducible
command-line builds. A project should record relative source paths,
include and library paths, compiler options, device versions, board profile
and simulation defaults. Keep personal window layout and transient inputs
outside the shared project. Treat downloaded descriptions as data and
never execute shell fragments from a catalog.

Start with a keyboard-driven console workspace on Linux. Separate the
editor buffer, build diagnostics, device state and debugger session from
rendering. Pass structured records between components. Keep ANSI escapes,
OS-specific process handling, filesystem paths and serial discovery at
the edges. Avoid a second compiler, interpreter or expression evaluator.
Add a graphical frontend after the console workflow proves the interfaces.

Aim for one offline package per supported desktop OS with local help,
examples and a tested SDK. The present driver is a POSIX shell script.
Windows support needs a packaged execution environment or a portable
driver, native process and serial adapters, and clean-machine tests.
Test macOS and Windows independently before advertising support.

## Workspace and catalog

Keep the editor central with project files and devices on the left,
locals, watches, frames and resource limits on the right, and separate
build, console and debugger panes below. Preserve keyboard navigation and
a compact layout. Surface the selected target and build identity at all
times. A failed build disables deployment of stale output.

Use the [driver and model contract](peripherals.md) to populate the device
catalog. A useful entry includes a wiring diagram, required services,
address choices, guest library version, hardware verification status,
simulated inputs, limitations and an example that builds offline. Flag
pin and address conflicts before starting. Prefer explicit selection over
guessing a part from its I²C address.

The lab exposes numeric sensor controls and an OLED framebuffer
with a terminal preview. A graphical widget can consume the same pixels.
Use virtual time and scripted input sequences to replay a demonstration in
CTest. Keep the runtime and headless tests free of graphical dependencies.

See the [delivery roadmap](roadmap.md) for sequencing and acceptance tests.

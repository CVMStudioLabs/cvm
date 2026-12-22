# CVM debug stream version 1

Use [the monitor agent](monitor.md#debug-an-installed-application) to debug an installed application slot.

See the [user guide](debugger.md#remote-debugging) for the Linux example.
The [agent](../src/debugger/agent.c) serves one session on a reliable
bidirectional byte stream. Call `cvm_agent` with an initialized `CvmLink`
(`failed` starts at zero), a VM with private buffers and a read-only image.
Read returns one unsigned byte or a negative value for failure. Write takes
a byte and a context and returns a nonnegative value on success. Flush
must push buffered output to the peer and return nonnegative on success.
Initialize the optional `wait` callback to NULL on synchronous targets.
The Pico firmware uses it after each instruction to honor guest delays
and cancel on USB disconnect. During a long delay it sends a single
`D` heartbeat with no payload every half second. This USB extension is
accepted only by the Studio USB adapter. Other DBG1 streams are unchanged.
The target needs the stepping object built with `CVM_STEP` and the agent
implementation. It does not need the source debugger or a shell.

Each tag is one ASCII byte. Every numeric field is an unsigned little-endian
32-bit word unless specifically described as bytes. No native structs or
pointers cross the link. The agent first sends four bytes `DBG1`, FNV-1a
of the complete executable, RAM capacity in bytes, register capacity and
frame capacity. Both peers start with the same image. The client sends R
to initialize the target and its own memory view. All requests are sequential.

| Client request | Payload | Agent behavior |
| --- | --- | --- |
| R | None | Clear RAM, initialize from the image and report S with zero executed. |
| C | Instruction budget (1–256), stop count (0–32), stop PCs | Step until budget, halt, trap or the next matching PC. Emit updates followed by S. |
| W | Nonzero RAM offset, length (1–4), exactly that many bytes | Check the entire range, collect the write, commit it, reply with byte K. |
| Q | None | End the session without a reply. |

| Agent update | Payload |
| --- | --- |
| O | One guest output byte. |
| I | No payload. The client must reply with one word containing an input byte or 0xffffffff for EOF. |
| M | RAM offset, byte count and written range after STORE, COPY, FILL, event delivery or an I²C receive. |
| S | Execution state described below. |

S begins with the number of instructions attempted, status (0 ready,
1 halted, 2 trapped), PC, register base, register count, SP, frame depth,
pending argument count, entering flag and result. Next comes a NUL-terminated
ASCII trap message, empty on success. The client accepts up to 127 text
bytes. Then send registers from index zero through the live prefix, with
length `base + count + (entering ? 0 : nargs)`. Send one frame per depth,
oldest first. Each frame contains return PC, saved register base, saved
count, saved SP and result register index.

The client applies M updates in order and never runs a second copy of a
target instruction. It evaluates conditions and handles watch snapshots.
The target checks stop PCs after stepping so resuming at a breakpoint
makes progress. The hosted agent can bind a local simulator profile with
`cvm_agent_host`. The existing M record also carries a delivered event
or the completed prefix of a receive. R resets devices and rewinds the
trace. Any future service that writes guest memory must describe its
changed ranges too. No model-control messages are sent over DBG1.

Use a private link. Version and checksum detect mistakes and do not
authenticate a peer. The stream has no resynchronization after corruption.
Terminate both ends on malformed or truncated data. The agent returns zero
on Q and a negative result on failure. A physical implementation must supply
its own device setup, buffering and timeout policy.

# Resident monitor development

The portable command interpreter in [monitor.h](../src/monitor/monitor.h)
uses caller-owned storage and no operating system or heap. Zero a Monitor,
assign its dispatch callback and context, and supply one byte at a time with
`mon_feed`. A callback receives up to five tokens, valid only during the call.
The verb is uppercase. Arguments preserve case. Use spaces or tabs between
tokens. CR, LF and CRLF delimit commands. Empty lines have no effect.
A malformed or overlong line (more than 639 bytes) is discarded through the
delimiter, so a truncated prefix cannot execute. Drop partial input on disconnect.

This is the hosted development path for the [Pico 2 roadmap](roadmap.md).
Board firmware and USB transport are separate milestones.

## Hosted shell

Build with CMake and start `bin/cvmmon`. Type `HELP` for commands, `INFO` for
the hosted firmware version and image limit, `MEM` for execution budgets,
and `QUIT` to disconnect. Use `--batch` to suppress the banner and prompts
when feeding a script. EOF drops any unterminated command. Errors start with
`ERR` and the next complete line can still be processed.

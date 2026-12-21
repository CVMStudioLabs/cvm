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

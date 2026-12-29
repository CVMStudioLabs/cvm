# Interactive C and BASIC

## Session contract

A session owns one language, one target and a private journal. Blank input
at the primary prompt does nothing. A draft can span lines. Compilation
and linking prepare a candidate. A rejected candidate never enters history
or runs code. After the VM accepts a cell, its effects persist, even if it
later traps. Never retry an uncertain execution automatically.

The workstation owns source, objects and symbols. The target owns RAM and
device state. Each new entry starts with a fresh stack. Older statements
are never called to reconstruct state. Reset discards the session.
The journal test separates pending, committed and independent input.

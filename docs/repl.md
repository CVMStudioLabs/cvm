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

## Token boundaries

The shared ANSI C scanner helpers return source spans without advancing
the caller on a failed match. The C scanner and preprocessor preserve
original case and physical columns. The span regression checks underscores,
digits and a keyword prefix beside an operator.

### BASIC lookahead

BASIC scans names, decimals, doubled-quote strings and punctuation without
parser state. The parser consumes spans and handles errors and conversion.
The mixed-case test uses NOT2 as a variable and an escaped quote.

## VM lifetime

The stepping API cvm_start_cell validates a candidate and retains the
previous data prefix. The caller must supply the exact previous data size
and preserve its layout. Only appended data is initialized. Automatic
locals and temporary register values have no lifetime across entries.
Tests cover fresh results, invalid entry points and oversized prefixes.

## Incremental linking

Use `cvmld --session ENTRY NEXT.cvr -g CELL.cvmd [PREVIOUS.cvr] CELL.cvo [archives...]`.
CVR1 retains all selected objects in order, including library members.
Only the new input is compiled. The linker resolves the complete ordered
image each time. Earlier data offsets and instruction indices remain stable.
Section pruning is disabled. Commit the candidate only after validation.
Tests check the second entry PC, retained symbols and growing data extent.

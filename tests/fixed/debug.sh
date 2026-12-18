#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/fixed-debug.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
bin/cvmcc -g examples/fixed/decimal.c -lfixed -o "$d/demo.cvm"
cat >"$d/commands" <<'END'
fixed 16 1556480
fixed 8 -128
fixed 31 1
fixed 0 0x80000000
fixed 31 0x40000000
c
END
bin/cvmdbg -x "$d/commands" "$d/demo.cvm" >"$d/out" 2>"$d/log"
grep -Fxq '0x0017c000 Q16.16 23.7500' "$d/log"
grep -Fxq '0xffffff80 Q24.8 -0.5000' "$d/log"
grep -Fxq '0x00000001 Q1.31 0.0000000004656612873077392578125' "$d/log"
grep -Fxq '0x80000000 Q32.0 -2147483648.0000' "$d/log"
grep -Fxq '0x40000000 Q1.31 0.5000' "$d/log"
test "$(cat "$d/out")" = 25.00

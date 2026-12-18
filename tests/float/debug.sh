#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/float-debug.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
bin/cvmcc -g examples/float/hypotenuse.c -lm -lguest -o "$d/demo.cvm"
cat >"$d/commands" <<'END'
break hypotenuse.c:7
c
locals
ptype x
ptype y
p length
set y = -2.25
p y
set x = 1.75
p x
c
END
bin/cvmdbg -x "$d/commands" "$d/demo.cvm" >"$d/out" 2>"$d/log"
for value in 'length = 5' 'y = 4' 'x = 3' float double 5; do
    grep -Fxq "$value" "$d/log"
done
test "$(grep -Fxc -- '-2.25' "$d/log")" = 2
test "$(grep -Fxc '1.75' "$d/log")" = 2
test "$(cat "$d/out")" = 'Length = 5.00'

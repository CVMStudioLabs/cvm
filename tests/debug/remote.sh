#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/remote.XXXXXXXX)
pid=
cleanup() {
    if [ -n "$pid" ]; then kill "$pid" 2>/dev/null || :; fi
    rm -rf "$d"
}
trap cleanup EXIT
mkfifo "$d/tx" "$d/rx"
case "$1" in
echo) source=examples/hal/console.c;;
trap) source=tests/traps/divide_zero.c;;
aggregate) source=tests/debug/values.c;;
*) source=tests/debug/source.c;;
esac
bin/cvmcc -g "$source" -o "$d/app.cvm"
case "$1" in
units) bin/cvmcc -g examples/counter/main.c examples/counter/counter.c -o "$d/app.cvm";;
legacy) bin/cvmcc -g -mcvm1 "$source" -o "$d/app.cvm";;
absent)
    if bin/cvmdbg --remote "$d/request" "$d/rx" "$d/app.cvm" 2>"$d/log"; then exit 1; else test "$?" = 125; fi
    test ! -e "$d/request"
    exit 0;;
stall|disconnect)
    (if [ "$1" = stall ]; then read -r ignored; else printf DBG; fi) <"$d/tx" >"$d/rx" &
    pid=$!
    if bin/cvmdbg --timeout 250 --remote "$d/tx" "$d/rx" "$d/app.cvm" 2>"$d/log"; then exit 1; else test "$?" = 125; fi
    if [ "$1" = stall ]; then grep -q 'remote timeout' "$d/log"; fi
    exit 0;;
truncated)
    ln -s /dev/null "$d/request"
    printf 'DBG' > "$d/broken"
    if bin/cvmdbg --remote "$d/request" "$d/broken" "$d/app.cvm" 2>"$d/log"; then exit 1; else test "$?" = 125; fi
    grep -q 'remote image or protocol mismatch' "$d/log"
    exit 0;;
esac
target=$d/app.cvm
if [ "$1" = mismatch ]; then
    target=$d/other.cvm
    bin/cvmcc examples/hal/console.c -o "$target"
fi
bin/cvmagent "$target" <"$d/tx" >"$d/rx" &
pid=$!
run() {
    printf '%s\n' "$@" >"$d/cmd"
    bin/cvmdbg --remote "$d/tx" "$d/rx" -x "$d/cmd" "$d/app.cvm" >"$d/out" 2>"$d/log"
}
case "$1" in
units)
    run 'break counter.c:6 if ticks == 4' c globals up globals 'delete #1' c
    grep -qx 'step = 2' "$d/log"
    grep -qx 'step = 5' "$d/log"
    grep -qx 'counter ok' "$d/out";;
legacy)
    run 'break add' c args c
    grep -qx 'n = 4' "$d/log"
    grep -q 'halted result 7' "$d/log";;
frames)
    run 'break add if n == 4' c args up locals down step finish c
    grep -qx 'n = 4' "$d/log"
    grep -qx 'x = 4' "$d/log"
    grep -q 'halted result 7' "$d/log";;
write)
    run 'until 10' 'set x = 9' 'watch x' c 'print x' c unwatch run
    grep -qx '12' "$d/log"
    grep -q 'halted result 12' "$d/log"
    grep -q 'halted result 7' "$d/log";;
echo)
    printf 'echo\000\377\n' >"$d/in"
    run c <"$d/in"
    cmp "$d/in" "$d/out";;
aggregate)
    run 'break values.c:9' c 'p array' 'p pair' c
    grep -qx '{2, 4, 6}' "$d/log"
    grep -qx '{a = 3, b = 9}' "$d/log";;
trap)
    run c bt
    grep -q 'division by zero' "$d/log";;
mismatch)
    if run c; then exit 1; else test "$?" = 125; fi
    grep -q 'remote image or protocol mismatch' "$d/log";;
esac
wait "$pid"
pid=

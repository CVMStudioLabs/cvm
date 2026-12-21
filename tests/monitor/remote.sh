#!/bin/sh
# Exercise the installed slot through the actual source debugger, including a
# mismatched host image. The test owns both ends of the FIFOs.
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/monitor.XXXXXXXX)
pid=
cleanup() {
  if [ -n "$pid" ]; then kill "$pid" 2>/dev/null || :; fi
  rm -rf "$d"
}
trap cleanup EXIT
bin/cvmcc -g examples/counter/main.c examples/counter/counter.c -o "$d/app.cvm"
bin/cvmctl --flash "$d/bank" upload "$d/app.cvm" demo
mkfifo "$d/request" "$d/reply"
bin/cvmmon --flash "$d/bank" --agent demo <"$d/request" >"$d/reply" &
pid=$!
if [ "$1" = mismatch ]; then
    bin/cvmcc examples/hal/console.c -o "$d/other.cvm"
    if bin/cvmdbg --remote "$d/request" "$d/reply" "$d/other.cvm" 2>"$d/log"; then exit 1; fi
    grep -q 'remote image or protocol mismatch' "$d/log"
else
    printf '%s\n' 'break counter.c:6 if ticks == 4' c globals up globals 'delete #1' c >"$d/script"
    bin/cvmdbg --remote "$d/request" "$d/reply" -x "$d/script" "$d/app.cvm" >"$d/out" 2>"$d/log"
    grep -qx 'step = 2' "$d/log"
    grep -qx 'step = 5' "$d/log"
    grep -qx 'counter ok' "$d/out"
    wait "$pid"
    pid=
fi

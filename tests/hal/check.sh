#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/hal.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
image="$d/image.cvm"
printf '\000\377A\r\n' > "$d/input"
bin/cvmcc examples/hal/console.c -o "$image"
case "$1" in
stdio|uart)
    bin/cvm --console "$1" --target sim "$image" < "$d/input" > "$d/out"
    cmp "$d/input" "$d/out";;
terminal)
    bin/cvm --console=stdio "$image" < "$d/input" > "$d/out"
    cmp "$d/input" "$d/out";;
raw)
    bin/cvmcc examples/hal/uart.c -o "$image"
    printf 'console\nU\n' > "$d/expected"
    for route in stdio uart; do
        bin/cvm --target=sim --console="$route" --profile "$image" > "$d/out" 2> "$d/log"
        cmp "$d/expected" "$d/out"
        grep -qx 'opcode NATIVE 2' "$d/log"
    done;;
debug)
    printf 'continue\nrestart\ncontinue\nquit\n' > "$d/script"
    bin/cvmdbg --console uart --target=sim -x "$d/script" --input "$d/input" "$image" > "$d/out" 2> "$d/log"
    cmp "$d/input" "$d/out"
    test "$(grep -c 'halted result 0 ' "$d/log")" = 2;;
commands)
    printf 'continue\nquit\n' | bin/cvmdbg --target sim --console=uart "$image" > "$d/out" 2> "$d/log"
    test ! -s "$d/out"
    grep -q 'halted result 0 ' "$d/log";;
invalid)
    for tool in bin/cvm bin/cvmdbg; do
        for name in uart unknown; do
            rc=0
            "$tool" --console "$name" "$image" < /dev/null 2> "$d/log" || rc=$?
            test "$rc" = 2
            grep -q 'usage:' "$d/log"
        done
    done;;
*) exit 2;;
esac

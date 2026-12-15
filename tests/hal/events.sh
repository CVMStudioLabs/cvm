#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/events.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
bin/cvmcc examples/hal/events.c -o "$d/image"
debug() {
    printf '%s\n' "$@" > "$d/commands"
    bin/cvmdbg --target sim-f446re -x "$d/commands" "$d/image" > "$d/out" 2> "$d/log"
}
case "$1" in
isolation)
    bin/board_isolation events < "$d/image";;
empty)
    bin/cvm --target sim-pico2 --profile "$d/image" > "$d/out" 2> "$d/log"
    test ! -s "$d/out"
    grep -qx 'opcode NATIVE 2' "$d/log";;
pause)
    debug step 'event 1 2 65' 'event 1 2 66' events events c events
    test "$(grep -c 'events pending 2 lost 0' "$d/log")" = 2
    grep -q 'events pending 0 lost 0' "$d/log"
    printf AB | cmp - "$d/out";;
overflow)
    set -- events
    i=0
    while [ "$i" -lt 16 ]; do
        set -- "$@" 'event 1 2 65'
        i=$((i+1))
    done
    debug "$@" 'event 1 2 66' events c events
    grep -q 'events pending 16 lost 1' "$d/log"
    grep -q 'events pending 0 lost 1' "$d/log"
    printf AAAAAAAAAAAAAAAA | cmp - "$d/out";;
restart)
    debug 'advance 10' 'event 1 2 65' restart devices events c
    grep -q 'millis 0' "$d/log"
    grep -q 'events pending 0 lost 0' "$d/log"
    test ! -s "$d/out";;
clock)
    debug 'advance 0xffffffff' 'advance 8' 'event 1 2 65' 'advance 5' events c
    grep -q 'oldest kind 1 source 2 value 65 timestamp_ms 7' "$d/log"
    printf A | cmp - "$d/out";;
watch)
    debug 'watch 16 16' 'event 1 2 65' c events c
    test "$(grep -c 'write at pc .* data 16 length 16' "$d/log")" = 1
    grep -q 'halted result 0' "$d/log"
    printf A | cmp - "$d/out";;
invalid)
    if debug 'event 1 2 0x100000000'; then exit 1; fi
    grep -q 'invalid command' "$d/log";;
esac

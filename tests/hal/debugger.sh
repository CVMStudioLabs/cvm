#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/hal-debugger.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
case "$1" in
pins) source=hal/board;;
i2c) source=vm/i2c;;
stdio|uart) source=hal/console;;
*) source=hal/events;;
esac
bin/cvmcc "examples/$source.c" -o "$d/image"
target=sim-f446re
session() {
    printf '%s\n' "$@" > "$d/commands"
    bin/cvmdbg --target "$target" -x "$d/commands" "$d/image" > "$d/out" 2> "$d/log"
}
case "$1" in
queue)
    session 'event 1 2 65' 'advance 12' 'event 1 2 66' events events c events
    test "$(grep -c '^event 2 kind 1 source 2 value 66 timestamp_ms 12$' "$d/log")" = 2
    grep -qx 'events pending 0 lost 0' "$d/log"
    printf AB | cmp - "$d/out";;
filter)
    session 'event 2 2 10' 'event 1 3 20' 'event 1 2 65' 'event 1 2 66' \
        'watch event 1 2' c events unwatch c
    test "$(grep -c '^delivered at pc' "$d/log")" = 1
    grep -q '^delivered at pc .* kind 1 source 2 value 65 ' "$d/log"
    grep -qx 'events pending 1 lost 0' "$d/log"
    printf AB | cmp - "$d/out";;
zero)
    session 'watch event 0' 'event 1 2 65' 'event 0 0 0' c c
    test "$(grep -c '^delivered at pc' "$d/log")" = 1
    grep -q '^delivered at pc .* kind 0 source 0 value 0 ' "$d/log"
    grep -q 'halted result 0' "$d/log";;
restart)
    session 'watch event' 'event 1 2 65' c restart 'event 1 2 66' c c
    test "$(grep -c '^delivered at pc' "$d/log")" = 2
    printf B | cmp - "$d/out";;
replace)
    session 'event 1 2 65' 'event 1 2 66' 'watch 16 16' 'watch event' c 'watch 16 16' c c
    test "$(grep -c '^delivered at pc' "$d/log")" = 1
    test "$(grep -c '^write at pc .* data 16 length 16' "$d/log")" = 1
    printf AB | cmp - "$d/out";;
pins)
    session devices 'gpio 0' c devices
    grep -qx 'green LED off' "$d/log"
    grep -qx 'green LED on' "$d/log"
    grep -qx 'user button released' "$d/log"
    grep -qx 'user button pressed' "$d/log"
    target=sim-pico2
    session devices c devices
    grep -qx 'green LED on' "$d/log"
    if grep -q '^user button' "$d/log"; then exit 1; fi;;
i2c)
    session 'i2c 7' c 'i2c 6 3' 'i2c 255' restart 'i2c 7'
    test "$(grep -cx 'I2C 0x50 reg 0x07: 00' "$d/log")" = 2
    grep -qx 'I2C 0x50 reg 0x06: 00 2a 00' "$d/log"
    grep -qx 'I2C 0x50 reg 0xff: 00' "$d/log";;
stdio|uart)
    printf 'events\n\000\377quit\n' > "$d/in"
    printf '%s\n' 'event 1 2 65' devices events 'i2c 7' 'watch event' c events > "$d/commands"
    bin/cvmdbg --target sim --console "$1" -x "$d/commands" "$d/image" \
        < "$d/in" > "$d/out" 2> "$d/log"
    cmp "$d/in" "$d/out"
    test "$(grep -cx 'events pending 1 lost 0' "$d/log")" = 2
    bin/cvmdbg --target sim --console "$1" --input "$d/in" "$d/image" \
        < "$d/commands" > "$d/out" 2> "$d/log"
    cmp "$d/in" "$d/out";;
invalid)
    for cmd in 'watch event -1' 'watch event 1 2 3' 'watch event 1 bogus' \
        'i2c' 'i2c 10 0' 'i2c 255 2' 'i2c 0xffffffff 1'; do
        if session "$cmd"; then exit 1; else test "$?" = 2; fi
    done
    target=vm
    for cmd in 'watch event' 'i2c 1' events; do
        if session "$cmd"; then exit 1; else test "$?" = 2; fi
    done;;
esac

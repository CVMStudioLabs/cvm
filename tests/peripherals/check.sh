#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/peripheral.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
img=$d/test.cvm
bin/cvmcc -g examples/peripherals/temperature.c -lperipherals -o "$img"
case "$1" in
sensor)
    for target in sim-feather sim-pico2 sim-f446re sim; do
        bin/cvm --target "$target" --emc2101 23 "$img" > "$d/out"
        grep -qx '23 C' "$d/out"
    done;;
limits)
    for n in -64 -1 0 9 10 100 127; do
        bin/cvm --target=sim-feather --emc2101="$n" "$img" > "$d/out"
        grep -Fqx -- "$n C" "$d/out"
    done;;
invalid)
    for n in -65 128 x 3.5 '' 999999999999999999999; do
        if bin/cvm --target sim-feather --emc2101="$n" "$img" 2>"$d/log"; then exit 1; else test "$?" = 2; fi
    done
    if bin/cvm --emc2101 12 "$img" 2>"$d/log"; then exit 1; else test "$?" = 2; fi;;
missing)
    if bin/cvm --target sim-feather "$img" 2>"$d/log"; then exit 1; else test "$?" = 125; fi
    grep -q 'native call failed' "$d/log";;
debug)
    printf '%s\n' devices 'temperature -20' c restart c >"$d/script"
    bin/cvmdbg --target sim-feather --emc2101 21 -x "$d/script" "$img" >"$d/out" 2>"$d/log"
    grep -qx 'I2C 0x4c EMC2101 21 C' "$d/log"
    printf '%s\n' '-20 C' '21 C' >"$d/expected"
    cmp "$d/expected" "$d/out";;
feather)
    bin/cvmcc examples/hal/board.c -o "$img"
    printf '%s\n' c devices >"$d/script"
    bin/cvmdbg --target sim-feather -x "$d/script" "$img" >"$d/out" 2>"$d/log"
    printf 'LED on\nno button\n' >"$d/expected"
    cmp "$d/expected" "$d/out"
    grep -qx 'red LED on' "$d/log"
    grep -q 'GPIO_OUTPUT 0x00000080' "$d/log"
    bin/cvmcc tests/peripherals/toggle.c -o "$img"
    bin/cvm --target sim-feather "$img";;
*) exit 2;;
esac

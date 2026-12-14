#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/board.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
image="$d/board.cvm"
bin/cvmcc examples/hal/board.c -o "$image"
printf 'LED on\nbutton released\n' > "$d/released"
printf 'LED on\nno button\n' > "$d/absent"
case "$1" in
portable)
    for target in sim sim-f446re sim-pico2; do
        bin/cvm --target "$target" "$image" > "$d/out"
        if [ "$target" = sim-pico2 ]; then
            cmp "$d/absent" "$d/out"
        else
            cmp "$d/released" "$d/out"
        fi
    done;;
isolation)
    bin/board_isolation < "$image";;
profile)
    bin/cvm --console=uart --target=sim-pico2 --profile "$image" > "$d/out" 2> "$d/log"
    cmp "$d/absent" "$d/out"
    grep -qx 'opcode NATIVE 4' "$d/log";;
debug)
    printf '%s\n' 'gpio 0' c devices restart c > "$d/commands"
    bin/cvmdbg --target sim-f446re -x "$d/commands" "$image" > "$d/out" 2> "$d/log"
    printf 'LED on\nbutton pressed\nLED on\nbutton released\n' > "$d/expected"
    cmp "$d/expected" "$d/out"
    grep -q 'board sim-f446re LED PA5 button PC13' "$d/log"
    grep -q 'GPIO_OUTPUT 0x00000020' "$d/log";;
watch)
    printf '%s\n' 'watch 0x40020014 4' c devices c > "$d/commands"
    bin/cvmdbg --target=sim-pico2 -x "$d/commands" "$image" > "$d/out" 2> "$d/log"
    grep -q 'GPIO_OUTPUT: 0x00000000 -> 0x02000000' "$d/log"
    grep -q 'board sim-pico2 LED GP25 button none' "$d/log"
    cmp "$d/absent" "$d/out";;
legacy_mask)
    bin/cvmcc examples/vm/gpio.c -o "$image"
    bin/cvm --target sim-pico2 "$image";;
plain)
    rc=0
    bin/cvm "$image" 2> "$d/log" || rc=$?
    test "$rc" = 125
    grep -q 'unbound native function' "$d/log";;
*) exit 2;;
esac

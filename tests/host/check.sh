#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/host.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
image="$d/image.cvm"
compile() {
    bin/cvmcc "$@" -o "$image"
}
failure() {
    expected=$1
    shift
    status=0
    "$@" > "$d/out" 2> "$d/log" || status=$?
    test "$status" = "$expected" || { cat "$d/log"; exit 1; }
}
case "$1" in
gpio|mmio|spi_uart|virtual_time|i2c|nested)
    src=examples/vm
    if [ "$1" = nested ]; then src=tests/host; fi
    for level in 0 1 2; do
        compile "-O$level" "$src/$1.c"
        bin/cvm --target sim "$image" > "$d/out"
        if [ "$1" = spi_uart ]; then
            printf 'A\n' > "$d/expected"
            cmp "$d/expected" "$d/out"
        fi
    done;;
profile)
    compile examples/vm/gpio.c
    bin/cvm --profile-pc --target=sim "$image" 2> "$d/log"
    grep -qx 'opcode NATIVE 3' "$d/log";;
debugger)
    compile examples/vm/gpio.c
    printf '%s\n' 'gpio 0x42' 'watch 0x40020014 4' c c c devices c restart devices > "$d/script"
    bin/cvmdbg -x "$d/script" --target sim "$image" 2> "$d/log"
    grep -q 'GPIO_OUTPUT: 0x00000000 -> 0x00000020' "$d/log"
    grep -q 'GPIO_OUTPUT: 0x00000020 -> 0x00000021' "$d/log"
    grep -q 'GPIO_OUTPUT: 0x00000021 -> 0x00000001' "$d/log"
    grep -q 'GPIO_INPUT 0x00000042 GPIO_OUTPUT 0x00000001' "$d/log"
    grep -q 'halted result 0 ' "$d/log"
    grep -q 'GPIO_INPUT 0x00000000 GPIO_OUTPUT 0x00000000' "$d/log";;
disabled)
    compile examples/vm/gpio.c
    failure 125 bin/cvm "$image"
    grep -q 'unbound native function' "$d/log"
    compile examples/vm/mmio.c
    failure 125 bin/cvm --target vm "$image"
    grep -q 'invalid memory access' "$d/log";;
unknown_target)
    compile examples/vm/fold.c
    failure 2 bin/cvm --target unknown "$image"
    failure 2 bin/cvmdbg --target=unknown "$image";;
legacy)
    compile -mcvm1 examples/vm/mmio.c
    bin/cvm --target sim "$image"
    failure 1 bin/cvmcc -mcvm1 examples/vm/gpio.c -o "$image"
    grep -q 'native calls require CVM2' "$d/log";;
aggregate)
    failure 1 bin/cvmcc tests/host/aggregate.c -o "$image"
    grep -q "expected scalar native argument" "$d/log";;
dynamic_id)
    failure 1 bin/cvmcc tests/host/dynamic_id.c -o "$image"
    grep -q 'unsupported constant expression' "$d/log";;
wrong_arity)
    compile tests/host/wrong_arity.c
    failure 125 bin/cvm --target sim "$image"
    grep -q 'invalid native argument count' "$d/log";;
readonly)
    compile tests/host/readonly.c
    failure 125 bin/cvm --target sim "$image"
    grep -q 'MMIO write denied' "$d/log";;
*) exit 2;;
esac

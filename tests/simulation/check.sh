#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/lab.XXXXXXXX)
pid=
cleanup() {
    if [ "$pid" ]; then kill "$pid" 2>/dev/null || :; fi
    rm -rf "$d"
}
trap cleanup EXIT
img=$d/a.cvm
trace=examples/simulation/weather.trace
case "$1" in
esp32p4-c|esp32p4-basic|esp32p4-debug)
    ext=c
    if [ "$1" = esp32p4-basic ]; then ext=bas; fi
    bin/cvmcc -g "examples/simulation/esp32p4.$ext" -lguest -o "$img"
    if [ "$1" = esp32p4-debug ]; then
        printf '%s\n' devices c > "$d/cmd"
        bin/cvmdbg --target sim-esp32p4 -x "$d/cmd" "$img" 2>"$d/log"
        grep -q 'board sim-esp32p4 LED OUT1 button IN0' "$d/log"
        grep -q 'halted result 0' "$d/log"
    else
        echo '25 gpio 1' >"$d/input"
        bin/cvm --target sim-esp32p4 --snapshot "$d/state" --replay "$d/input" "$img" >"$d/out"
        printf 'LED on\npressed\n25\n' >"$d/expected"
        cmp "$d/expected" "$d/out"
        grep -q 'board 25 0 2$' "$d/state"
    fi;;
realtime-options)
    bin/cvmcc examples/basic/blink.bas -o "$img"
    reject_pacing() {
        if bin/cvm --real-time "$@" "$img" 2>"$d/error"; then exit 1; fi
        grep -q 'requires a simulator run' "$d/error"
    }
    reject_pacing
    reject_pacing --target sim --verify
    reject_pacing --target sim --resources
    reject_pacing --target sim --profile
    bin/cvm --target sim-pico2 --snapshot "$d/fast" "$img" >"$d/out"
    bin/cvm --target sim-pico2 --real-time --snapshot "$d/paced" "$img" >"$d/live"
    cmp "$d/fast" "$d/paced"
    cmp "$d/out" "$d/live";;
tmp102-samples)
    bin/cvmcc examples/peripherals/tmp102.c -lperipherals -o "$img"
    sample() {
        echo "0 0x48 temperature16 $1" > "$d/input"
        test "$(bin/cvm --target sim-pico2 --tmp102=0 --replay "$d/input" "$img")" = "$2 C"
    }
    sample -640 -40.0000
    sample -1 -0.0625
    sample 0 0.0000
    sample 401 25.0625
    sample 2000 125.0000;;
tmp102-faults)
    bin/cvmcc tests/simulation/tmp102.c -lperipherals -o "$img"
    echo '0 0x48 timeout 1' > "$d/input"
    status=0
    bin/cvm --target sim-pico2 "$img" || status=$?
    test "$status" = 3
    bin/cvm --target sim-pico2 --tmp102 23 --replay "$d/input" "$img" || status=$?
    test "$status" = 2;;
tmp102-options)
    bin/cvmcc examples/peripherals/tmp102.c -lperipherals -o "$img"
    reject() {
        status=0
        bin/cvm "$@" "$img" 2>"$d/log" || status=$?
        test "$status" = 2
    }
    reject --tmp102 10
    reject --target sim-pico2 --tmp102 -41
    reject --target sim-pico2 --tmp102 126
    reject --target sim-pico2 --tmp102 1 --tmp102 2
    reject --target sim-pico2 --ssd1306=0x48
    reject --target sim-pico2 --ssd1306 --ssd1306=0x3d;;
thermometer)
    bin/cvmcc -g examples/simulation/thermometer.c -lperipherals -lfixed -o "$img"
    bin/cvm --target sim-pico2 --tmp102 23 --ssd1306=0x3d \
        --replay examples/simulation/thermometer.trace --capture "$d/panel" "$img" >"$d/out"
    printf '%s\n' '23 C' '-5.0625 C' 'sensor unavailable' '12.5 C' '27 C' >"$d/expected"
    cmp "$d/expected" "$d/out"
    test "$(wc -c <"$d/panel")" -eq 5170
    printf '%s\n' 'temperature 19' c display restart 'control 0x48 temperature16 -1' c >"$d/cmd"
    bin/cvmdbg --target sim-pico2 --tmp102 23 --ssd1306=0x3d -x "$d/cmd" "$img" >"$d/out" 2>"$d/log"
    grep -q '^SSD1306 (' "$d/log"
    test "$(head -1 "$d/out")" = '19 C'
    test "$(tail -1 "$d/out")" = '-0.0625 C';;
events)
    bin/cvmcc examples/hal/events.c -o "$img"
    printf '0 event 1 2 65\n0 event 1 2 66\n' >"$d/input"
    test "$(bin/cvm --target sim-feather --replay "$d/input" "$img")" = AB;;
gpio)
    bin/cvmcc examples/hal/board.c -o "$img"
    echo '0 gpio 0' >"$d/input"
    bin/cvm --target sim-f446re --replay "$d/input" "$img" >"$d/out"
    grep -q 'button pressed' "$d/out";;
range|transfer|partial|errors)
    bin/cvmcc "tests/simulation/$1.c" -o "$img"
    echo '0 0x4c timeout 1' > "$d/input"
    bin/cvm --target sim-feather --emc2101 23 --replay "$d/input" "$img";;
local|remote)
    bin/cvmcc -g tests/simulation/watch.c -o "$img"
    printf '%s\n' 'watch sample' c 'p sample' c > "$d/cmd"
    if [ "$1" = remote ]; then
        mkfifo "$d/tx" "$d/rx"
        bin/cvmagent --target sim-feather --emc2101 23 "$img" <"$d/tx" >"$d/rx" &
        pid=$!
        bin/cvmdbg --remote "$d/tx" "$d/rx" -x "$d/cmd" "$img" 2>"$d/log" || { cat "$d/log"; exit 1; }
        wait "$pid"
        pid=
    else
        bin/cvmdbg --target sim-feather --emc2101 23 -x "$d/cmd" "$img" 2>"$d/log" || { cat "$d/log"; exit 1; }
    fi
    grep -qx '{23, 0}' "$d/log"
    grep -q 'write at pc .*length 1' "$d/log"
    grep -q 'halted result 0' "$d/log";;
*)
    bin/cvmcc -g examples/simulation/weather.c -lperipherals -o "$img"
    simulate() { bin/cvm --target sim-feather --emc2101 0 --ssd1306 "$@" "$img"; }
    case "$1" in
    replay)
        printf '%s\n' '23 C' '-5 C' 'sensor unavailable' '12 C' '27 C' >"$d/expected"
        for i in 1 2; do
            simulate --replay "$trace" --capture "$d/$i.pbm" >"$d/out"
            cmp "$d/expected" "$d/out"
        done
        cmp "$d/1.pbm" "$d/2.pbm"
        test "$(wc -c <"$d/1.pbm")" -eq 5170
        dd if="$d/1.pbm" of="$d/first" bs=1034 count=1 2>/dev/null
        dd if="$d/1.pbm" of="$d/last" bs=1034 skip=4 2>/dev/null
        if cmp -s "$d/first" "$d/last"; then exit 1; fi;;
    controls)
        printf '%s\n' controls 'control 0x4c temperature 53' screen c display restart c >"$d/cmd"
        bin/cvmdbg --target sim-feather --ssd1306 --emc2101 0 --replay "$trace" -x "$d/cmd" "$img" >"$d/out" 2>"$d/log"
        grep -Fxq '0x4c temperature 23 degC [-64,127]' "$d/log"
        grep -q 'temperature 53 degC' "$d/log"
        grep -q '^SSD1306 (' "$d/log"
        test "$(head -1 "$d/out")" = '53 C'
        test "$(sed -n '6p' "$d/out")" = '23 C';;
    invalid)
        for bad in '0 0x4c temperature 128' '5 0x4c online -1' '1 0x4c missing 0' '1 0x4d timeout 1' '1 0x4c timeout 1' 'bad'; do
            printf '%s\n' '2 0x4c online 1' "$bad" > "$d/bad"
            if simulate --replay "$d/bad" >"$d/out" 2>"$d/log"; then exit 1; fi
            test ! -s "$d/out"
            grep -q 'invalid simulation input' "$d/log"
        done;;
    esac;;
esac

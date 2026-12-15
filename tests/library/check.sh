#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/archive.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
for name in add inc spare; do
    bin/cvmcc -g -c "tests/library/$name.c" -o "$d/$name.cvo"
done
bin/cvmar "$d/libcalc.cva" "$d/inc.cvo" "$d/add.cvo" "$d/spare.cvo"
case "$1" in
archive)
    bin/cvmcc -g tests/library/main.c -L "$d" -l calc -Map "$d/map" -o "$d/test.cvm"
    grep -q ' unused unit' "$d/map"
    if grep -q ' spare unit' "$d/map"; then exit 1; fi
    printf 'break add\nc\nargs\nc\n' > "$d/script"
    bin/cvmdbg -x "$d/script" "$d/test.cvm" 2>"$d/log"
    grep -qx 'x = 40' "$d/log"
    grep -q 'halted result 42' "$d/log";;
collect)
    bin/cvmcc -g --gc-sections tests/library/main.c "$d/libcalc.cva" -Map "$d/map" -o "$d/test.cvm"
    if grep -q unused "$d/map"; then exit 1; fi
    bin/cvm "$d/test.cvm" || test "$?" = 42
    printf 'info functions\n' > "$d/script"
    bin/cvmdbg -x "$d/script" "$d/test.cvm" 2>"$d/log"
    grep -q 'increment at' "$d/log";;
bundle)
    bin/cvmcc --standalone tests/library/main.c -L"$d" -lcalc -o "$d/app"
    (cd "$d" && ./app) || test "$?" = 42
    bin/cvmcc --standalone examples/vm/local_string.c -o "$d/text"
    test "$("$d/text")" = bat;;
esac

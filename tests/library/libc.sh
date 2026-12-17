#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/libc.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
for opt in -O0 -O1 -O2; do
    bin/cvmcc "$opt" "examples/libc/$1.c" -lguest -o "$d/test.cvm"
    case "$1" in
    files|positions|file_bounds|scan_file)
        runner=$PWD/bin
        (cd "$d" && "$runner/cvm" --files test.cvm)
        (cd "$d" && printf "c\nr\nc\n" | "$runner/cvmdbg" --files test.cvm 2>log && grep -q "halted result 0" log);;
    denied) runner=$PWD/bin; (cd "$d" && "$runner/cvm" test.cvm && test ! -e blocked);;
    scan_console) echo "-123," | bin/cvm "$d/test.cvm";;
    terminate) test "$(bin/cvm "$d/test.cvm")" = BA;;
    exit)
        if bin/cvm "$d/test.cvm"; then exit 1; else test $? = 42; fi
        printf "c\n" | bin/cvmdbg "$d/test.cvm" 2>"$d/log"
        grep -q "halted result 42" "$d/log";;
    assertion)
        if bin/cvm "$d/test.cvm" 2>"$d/log"; then exit 1; fi
        grep -qx "Assertion failed" "$d/log";;
    errors) bin/cvm "$d/test.cvm" 2>"$d/log"; grep -qx "input: I/O error" "$d/log";;
    words)
        printf "one two\nthree" | bin/cvm "$d/test.cvm" >"$d/out"
        grep -qx "lines=1 words=3 bytes=13" "$d/out";;
    streams)
        echo abc | bin/cvm "$d/test.cvm" >"$d/out" 2>"$d/err"
        grep -qx abc "$d/out"
        grep -qx "error 42" "$d/err";;
    *) bin/cvm "$d/test.cvm";;
    esac
done

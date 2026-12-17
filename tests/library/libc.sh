#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/libc.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
for opt in -O0 -O1 -O2; do
    bin/cvmcc "$opt" "examples/libc/$1.c" -lguest -o "$d/test.cvm"
    case "$1" in
    streams)
        echo abc | bin/cvm "$d/test.cvm" >"$d/out" 2>"$d/err"
        grep -qx abc "$d/out"
        grep -qx "error 42" "$d/err";;
    *) bin/cvm "$d/test.cvm";;
    esac
done

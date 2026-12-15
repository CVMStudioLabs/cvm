#!/bin/sh
# Compare the externally observable result of one defined C89 program.
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d build/differential.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
source=examples/vm/$2.c
# Reopen the same input for every run, even when CTest owns a terminal.
input=/dev/null
case "$2" in
    switch)
        input=$d/input
        printf 'abcabz\n' >"$input";;
esac
"$1" -std=c89 -pedantic-errors -O0 "$source" -o "$d/native"
expected=0
"$d/native" <"$input" >"$d/native.out" 2>"$d/native.err" || expected=$?
for level in 0 1 2; do
    bin/cvmcc "-O$level" "$source" -o "$d/program.cvm"
    actual=0
    bin/cvm "$d/program.cvm" <"$input" >"$d/guest.out" 2>"$d/guest.err" || actual=$?
    if [ "$expected" != "$actual" ] || ! cmp "$d/native.out" "$d/guest.out" ||
       ! cmp "$d/native.err" "$d/guest.err"; then
        echo "$1 $source at -O$level returned $actual, expected $expected" >&2
        cat "$d/guest.err" >&2
        exit 1
    fi
done

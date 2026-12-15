#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/bootstrap.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
bin/cvmcc -DCVM_BOOTSTRAP --standalone src/scan.c -lguest -o "$d/scan"
case "$1" in
self) bin/cvmcc -DCVM_BOOTSTRAP -E src/scan.c >"$d/input";;
tokens) cat tests/debug/source.c >"$d/input";;
invalid)
    printf '"unterminated\n' >"$d/input"
    if "$d/scan" <"$d/input" >"$d/error"; then exit 1; else test "$?" = 1; fi
    grep -q 'unterminated literal' "$d/error"
    exit 0;;
esac
bin/cvmscan <"$d/input" >"$d/expected"
"$d/scan" <"$d/input" >"$d/actual"
test -s "$d/actual"
cmp "$d/expected" "$d/actual"

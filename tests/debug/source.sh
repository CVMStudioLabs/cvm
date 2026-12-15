#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/source.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
src=tests/debug/source.c
img=$d/a.cvm
bin/cvmcc -g "$src" -o "$img"
run() {
    printf '%s\n' "$@" > "$d/cmd"
    bin/cvmdbg -x "$d/cmd" "$img" > "$d/out" 2> "$d/log" || { cat "$d/log"; exit 1; }
}
case "$1" in
map)
    bin/cvmcc -O0 "$src" -o "$d/plain.cvm"
    cmp "$d/plain.cvm" "$img"
    grep -q " S 10 $src" "$d/a.cvmd"
    grep -q ' F add$' "$d/a.cvmd";;
object)
    bin/cvmcc -g -c "$src" -o "$d/a.cvo"
    bin/cvmcc -g "$d/a.cvo" -o "$d/b.cvm"
    cmp "$d/a.cvmd" "$d/b.cvmd"
    if bin/cvmcc -O2 -g "$src" -o "$img"; then exit 1; fi;;
esac

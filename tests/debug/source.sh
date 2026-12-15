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
symbols)
    run 'info functions' 'break add' c list 'delete add' 'break source.c:5' c where
    grep -q 'add at tests/debug/source.c:5' "$d/log"
    grep -q '^> *3 .*static int add' "$d/log";;
mismatch)
    echo 'int main(void) {return 0;}' > "$d/other.c"
    bin/cvmcc "$d/other.c" -o "$img"
    run where c
    grep -q 'mismatched debug map' "$d/log"
    grep -q 'halted result 0' "$d/log";;
step)
    run step next step bt
    grep -q 'add at tests/debug/source.c:3' "$d/log"
    grep -A1 '#1 caller' "$d/log" | grep -q 'main at tests/debug/source.c:10';;
over)
    run 'until 10' next
    grep -q 'main at tests/debug/source.c:11' "$d/log";;
finish)
    run 'break add' c stepi nexti finish
    tail -5 "$d/log" | grep -q 'main at tests/debug/source.c:10';;
frames)
    run 'break add' c args up locals down step args
    grep -qx 'n = 4' "$d/log"
    grep -qx 'x = 4' "$d/log";;
variables)
    run 'break source.c:5' c globals locals 'print value' 'ptype total'
    grep -qx 'total = 3' "$d/log"
    grep -qx 'value = 7' "$d/log"
    grep -qx 'int' "$d/log";;
scope)
    bin/cvmcc -g tests/debug/values.c -o "$img"
    run 'until 9' locals 'ptype pair' 'until 11' locals
    grep -qx 'x = 7' "$d/log"
    grep -qx 'x = 1' "$d/log"
    grep -qx 'pair = {a = 7, b = 9}' "$d/log"
    grep -qx 'array = {2, 4, 6}' "$d/log";;
esac

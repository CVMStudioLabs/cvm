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
optimized)
    bin/cvmcc -O1 -g "$src" -o "$img"
    run 'break add' c args up locals down finish c
    grep -qx 'n = 4' "$d/log"
    grep -qx 'x = 4' "$d/log"
    grep -q 'halted result 7' "$d/log";;
sidebar)
    COLUMNS=132 LINES=42
    export COLUMNS LINES
    run 'break add' c screen up screen
    grep -q '| n = 4' "$d/log"
    grep -q '| x = 4' "$d/log"
    grep -q '| >#1 main' "$d/log"
    grep -q '^.\{132\}$' "$d/log"
    COLUMNS=48
    run screen
    grep -q '^.\{48\}$' "$d/log";;
recall)
    run 'until 10' 'p x' '!!' '!2' history 'complete ste'
    test "$(grep -cx 4 "$d/log")" = 3
    grep -qx '2  p x' "$d/log"
    grep -qx stepi "$d/log";;
expires)
    run 'break source.c:5' c 'watch value' finish 'info watches'
    grep -q 'watch #1 left scope' "$d/log";;
relink)
    cp "$img" "$d/old"
    sed 's/total/renamed/g' "$src" > "$d/new.c"
    bin/cvmcc -O0 "$d/new.c" -o "$img"
    cmp "$img" "$d/old"
    test ! -e "$d/a.cvmd"
    echo unrelated > "$d/a.cvmd"
    bin/cvmcc -O0 "$src" -o "$img"
    grep -qx unrelated "$d/a.cvmd";;
coincident)
    run 'until 10' 'watch x' 'tbreak source.c:11' c 'info breakpoints' c
    grep -q 'write at pc' "$d/log"
    grep -q 'breakpoint at pc .*hit 1' "$d/log"
    if grep -q 'enabled temporary' "$d/log"; then exit 1; fi;;
promotions)
    bin/cvmcc -g tests/debug/values.c -o "$img"
    run 'until 9' 'p (x << 1u) > -1' 'p (1 + p) - p' 'p -1u > 0' 'p ~pair.b < 0'
    test "$(grep -cx 1 "$d/log")" = 4;;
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
    bin/cvmcc "$d/other.c" -o "$d/other.cvm"
    cp "$d/other.cvm" "$img"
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
expr)
    bin/cvmcc -g tests/debug/values.c -o "$img"
    run 'until 9' 'p (array[1] + p->b) * 2' 'p *(&x)' 'p (x & 4) != 0 && 1' 'p 0 && (1 / 0)'
    for v in 26 7 1 0; do grep -qx "$v" "$d/log"; done;;
assign)
    bin/cvmcc -g tests/debug/values.c -o "$img"
    run 'until 9' 'set x = array[2] + 5' 'set p->b = 65537' 'p pair.b' c
    grep -qx '1' "$d/log"
    grep -q 'halted result 12 ' "$d/log";;
invalid_expr)
    for expr in 'p 1 / 0' 'p 4 << 32' 'p *(int *)0' 'set 4 = 5' 'p add(3)' 'p *(int *)0x40020014'; do
        printf '%s\n' "$expr" > "$d/cmd"
        if bin/cvmdbg -x "$d/cmd" "$img" 2>"$d/log"; then exit 1; fi
        grep -q 'invalid expression' "$d/log"
    done;;
conditional)
    run 'break add if n == 4' c 'info breakpoints' 'disable 1' 'info breakpoints' 'enable 1' 'delete #1' c
    grep -q '#1 enabled pc .* hits 1 n == 4' "$d/log"
    grep -q '#1 disabled pc' "$d/log";;
temporary)
    run 'break add if n > 5' 'tbreak source.c:11' c 'info breakpoints' restart c
    test "$(grep -c 'breakpoint at pc' "$d/log")" = 1
    grep -q 'halted result 7' "$d/log";;
watches)
    run 'until 10' 'watch x' 'rwatch total' 'cwatch x' 'info watches' c c 'unwatch 2' c
    grep -q '^read at pc' "$d/log"
    test "$(grep -c '^write at pc' "$d/log")" = 2
    grep -q 'halted result 7' "$d/log";;
screen)
    run 'break source.c:10' screen c screen
    grep -Fq "*>     10 |   x = add(x)" "$d/log"
    grep -q 'CVM   paused' "$d/log";;
tui)
    printf '%s\n' step next c > "$d/cmd"
    bin/cvmdbg --tui -x "$d/cmd" "$img" >"$d/out" 2>"$d/log"
    grep -Fq '[?1049l' "$d/log"
    grep -q 'CVM   halted' "$d/log"
    test ! -s "$d/out";;
run)
    run 'break main' run 'delete main' c run
    test "$(grep -c 'halted result 7' "$d/log")" = 2;;
esac

#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/debug.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
image="$d/image.cvm"
log="$d/log"
compile() {
    bin/cvmcc "$@" -o "$image"
}
session() {
    printf '%s\n' "$@" > "$d/commands"
    bin/cvmdbg -x "$d/commands" "$image" > "$d/out" 2> "$log" || { cat "$log"; exit 1; }
}
has() {
    grep -Fq -- "$1" "$log" || { cat "$log"; exit 1; }
}
count() {
    test "$(grep -Fc -- "$2" "$log" || :)" -eq "$1" || { cat "$log"; exit 1; }
}
case "$1" in
trap)
    compile tests/traps/divide_zero.c
    session 'disasm 1 5' 'break 4' c s c bt s
    has 'pc 4  LOAD'
    has 'pc 5  SDIV'
    count 2 'trap at pc 5: division by zero'
    has 'r0 = 0x00000005 (5)'
    has 'r1 = 0x00000000 (0)'
    has '#0 pc 5';;
legacy)
    compile -mcvm1 examples/vm/recursion.c
    session c
    has 'halted result 144 ';;
breakpoint)
    compile examples/vm/back_edge.c
    cp "$image" "$d/original"
    session 'break 5' c c 'delete 5' c
    count 2 'breakpoint at pc 5'
    has 'halted result 21 '
    cmp "$image" "$d/original";;
next)
    compile examples/vm/recursion.c
    session 'break 12' c n regs c
    has '-> pc 13  RET'
    has 'depth 0 '
    has 'halted result 144 ';;
nested)
    compile examples/vm/recursion.c
    session 'break 12' c 'break 3' n bt 'delete 3' c
    has 'breakpoint at pc 3'
    has '#12 caller pc 12'
    has 'halted result 144 ';;
pending)
    compile examples/vm/direct_calls.c
    session 'break 19' c s regs s regs s regs c
    has 'pending 1'
    has 'arg 0 = 0x00000014'
    has 'arg 1 = 0x00000005'
    has 'depth 1 sp 16 pending 2'
    has 'halted result 25 ';;
watch)
    compile examples/vm/volatile_word.c
    session 'watch 16 4' c 'mem 16 4' c unwatch c
    has 'write at pc 4 data 16 length 4'
    has 'data 16: 02 00 00 00'
    has 'data 16: 02 -> 03'
    has 'halted result 3 ';;
copy|fill|failed_store)
    bin/cvmld tests/debug/writes.cvo > "$image"
    case "$1" in
    copy)
        session 'watch 17 2' c 'mem 16 4'
        has 'write at pc 5 data 17 length 2'
        has 'data 17: 02 -> 01'
        has 'data 16: 01 01 02 03';;
    fill)
        session 'watch 18 1' c c
        count 2 'write at pc'
        has 'write at pc 9 data 18 length 1'
        has 'data 18: 02 -> 10';;
    failed_store)
        session 'watch 0 1' c
        count 0 'write at pc'
        has 'trap at pc 11: invalid memory access';;
    esac;;
limit)
    compile examples/vm/back_edge.c
    session 'continue 3' c
    has 'instruction limit reached'
    has '-> pc 4  IMM'
    has 'halted result 21 ';;
io)
    compile examples/vm/echo.c
    printf 'hello\n' > "$d/input"
    session c s c < "$d/input"
    cmp "$d/input" "$d/out"
    count 3 'halted result 0 ';;
input_file)
    compile examples/vm/echo.c
    printf 'quit\n' > "$d/input"
    printf 'continue\nquit\n' | bin/cvmdbg --input "$d/input" "$image" > "$d/out" 2> "$log"
    cmp "$d/input" "$d/out";;
bounds)
    compile examples/vm/fold.c
    for cmd in 'mem 4294967295 2' 'watch 1 4294967295' 'disasm 1 99' 'break -1' 'next 0'; do
        printf '%s\n' "$cmd" > "$d/commands"
        rc=0
        bin/cvmdbg -x "$d/commands" "$image" 2> "$log" || rc=$?
        test "$rc" = 2
        has 'invalid command'
    done;;
restart)
    bin/cvmld tests/debug/writes.cvo > "$image"
    session 'watch 17 1' c restart c
    count 2 'data 17: 02 -> 01';;
malformed)
    printf 'invalid image 00' > "$image"
    rc=0
    bin/cvmdbg "$image" </dev/null 2> "$log" || rc=$?
    test "$rc" = 125
    has 'bad magic';;
esac

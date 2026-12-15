#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/options.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
src=tests/options
image="$d/test.cvm"
run() {
    expected=$1; shift
    rc=0
    bin/cvm "$@" "$image" >"$d/out" 2>"$d/err" || rc=$?
    if [ "$rc" -ne "$expected" ]; then cat "$d/err"; exit 1; fi
}
reject() {
    rc=0
    bin/cvmcc "$@" -o "$image" 2>"$d/err" || rc=$?
    test "$rc" -ne 0 && test ! -e "$image" || exit 1
}
case "$1" in
deps)
    bin/cvmcc -c -MD examples/vm/static_null.c -o "$d/test.cvo"
    grep -q 'include/stddef.h' "$d/test.d"
    bin/cvmcc -c -MMD -MF "$d/file.d" examples/vm/static_null.c -o "$d/test file.cvo"
    grep -Fxq "$d/test\ file.cvo: examples/vm/static_null.c" "$d/file.d"
    bin/cvmcc -c -MMD -Itests/options/first tests/options/search.c -o "$d/file.cvo"
    grep -q 'first/config.h' "$d/file.d";;
shadow)
    bin/cvmcc -Wall tests/options/shadow.c -o "$d/ok" 2>"$d/warn"
    grep -q "tests/options/shadow.c:3: warning: declaration of 'x'" "$d/warn"
    reject -Werror -Wshadow tests/options/shadow.c
    grep -q "error: declaration of 'x'" "$d/err";;
legacy)
    bin/cvmcc -mcvm1 examples/vm/direct_calls.c -o "$image"
    test "$(head -c 4 "$image")" = CVM1
    run 25;;
mixed_objects)
    bin/cvmcc -mcvm1 -c examples/counter/counter.c -o "$d/old.cvo"
    bin/cvmcc -c examples/counter/main.c -o "$d/new.cvo"
    reject -mcvm1 "$d/new.cvo" "$d/old.cvo"
    bin/cvmcc "$d/new.cvo" "$d/old.cvo" -o "$image"
    run 0
    test "$(cat "$d/out")" = 'counter ok';;
compact_calls)
    bin/cvmcc examples/vm/direct_calls.c -o "$image"
    test "$(head -c 4 "$image")" = CVM2
    run 25 --profile
    grep -qx 'opcode CALL1 2' "$d/err"
    grep -qx 'opcode CALLD 2' "$d/err"
    grep -qx 'opcode BGEI 2' "$d/err"
    grep -qx 'opcode ADDI 2' "$d/err";;
wide_target)
    awk 'BEGIN {print "CVO2"; print "L main"; print "I 0 1 0 0 -"; print "I 27 0 0 0 far";
                for (i=0;i<256;i++) print "I 31 0 0 0 -";
                print "L far"; print "I 1 0 298 0 -"; print "I 31 0 0 0 -"}' > "$d/jump.cvo"
    bin/cvmld "$d/jump.cvo" > "$image"
    run 42 --profile-pc
    grep -qx 'pc 260 1' "$d/err";;
include_order)
    bin/cvmcc -I"$src/second" "$src/search.c" -I "$src/first" -o "$image"
    run 2;;
include_spaces)
    cp -R "$src/first" "$d/with space"
    bin/cvmcc -nostdinc -I "$d/with space" -o"$image" "$src/search.c"
    run 1;;
quoted)
    bin/cvmcc -I "$src/first" -nostdinc "$src/quoted.c" -o "$image"
    run 3;;
nostdinc)
    reject -nostdinc examples/primes.c
    grep -q stdio.h "$d/err";;
macros)
    bin/cvmcc -DREMOVED -U REMOVED -D 'BASE=6 * 7' -DENABLED "$src/macros.c" -o "$image"
    run 43;;
syntax_only)
    bin/cvmcc -fsyntax-only tests/keywords.c
    if bin/cvmcc -fsyntax-only tests/invalid/expression.c 2>"$d/err"; then exit 1; fi
    grep -q 'expected expression' "$d/err";;
library_path)
    bin/cvmcc -L "$d" examples/primes.c -o "$image";;
library)
    reject examples/primes.c -lmath
    grep -q 'library not found' "$d/err";;
bad_opt)
    reject -O9 examples/primes.c
    grep -q 'unknown option' "$d/err";;
fold)
    bin/cvmcc -O2 examples/vm/fold.c -o "$image"
    run 42 --profile-pc
    grep -qx 'instructions 3' "$d/err"
    grep -qx 'opcode IMM 1' "$d/err"
    grep -qx 'pc 3 1' "$d/err"
    test "$(grep -c '^pc ' "$d/err")" = 3;;
reuse)
    for level in 0 1 2; do
        bin/cvmcc -O"$level" examples/vm/recursion.c -o "$image"
        run 144 --profile
        awk '/^peak_registers / {print $2}' "$d/err" > "$d/reg$level"
        grep -qx 'peak_frames 12' "$d/err"
    done
    test "$(cat "$d/reg1")" -lt "$(cat "$d/reg0")"
    grep -qx 'peak_stack_bytes 0' "$d/err";;
volatile)
    bin/cvmcc -O2 examples/vm/volatile_word.c -o "$image"
    run 3 --profile
    grep -qx 'opcode STORE 2' "$d/err"
    grep -qx 'opcode LOAD 2' "$d/err";;
profile_io)
    bin/cvmcc examples/vm/local_string.c -o "$image"
    run 0 --profile
    test "$(cat "$d/out")" = bat
    grep -qx 'opcode PUTS 1' "$d/err"
    if grep -q '^pc ' "$d/err"; then exit 1; fi;;
profile_trap)
    bin/cvmcc tests/traps/dead_division.c -o "$image"
    run 125 --profile-pc
    grep -qx 'opcode SDIV 1' "$d/err"
    grep -qx 'cvm: division by zero' "$d/err";;
budget)
    bin/cvmcc examples/vm/recursion.c -o "$image"
    run 125 --budget 10
    grep -q 'instruction budget exhausted' "$d/err"
    run 144 --budget 100000
    run 2 --budget 0;;
verify)
    bin/cvmcc examples/hal/board.c -o "$image"
    run 125 --verify
    grep -q 'unbound native' "$d/err"
    run 0 --verify --target sim
    test ! -s "$d/out";;
resources)
    bin/cvmcc examples/vm/local_string.c -o "$image"
    run 0 --resources --ram 1024 --registers 128 --frames 8
    grep -qx "image_bytes $(wc -c < "$image")" "$d/out"
    hash=$(awk '/^checksum / {print $2}' "$d/out")
    grep -qx 'ram_limit 1024' "$d/out"
    grep -qx 'configured_buffer_bytes 1696' "$d/out"
    if grep -qx bat "$d/out"; then exit 1; fi
    run 0 --expect "$hash"
    printf 'X' >> "$image"
    run 125 --expect "$hash"
    grep -q 'checksum mismatch' "$d/err";;
limits)
    bin/cvmcc examples/vm/recursion.c -o "$image"
    run 125 --frames 2
    grep -q 'stack exhausted' "$d/err"
    run 2 --ram 0
    run 2 --registers 4294967296
    run 144 --frames 16 --ram 512;;
profile_totals)
    bin/cvmcc examples/primes.c -o "$image"
    run 0 --profile-pc
    awk '/^instructions/ {total=$2} /^pc / {pc+=$3} /^opcode / {ops+=$3}
         END {exit !(total>0 && pc==total && ops==total)}' "$d/err";;
*) exit 2;;
esac

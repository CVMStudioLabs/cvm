#!/bin/sh
set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
reject() {
    if "$@" > "$d/bad" 2> "$d/error"; then
        echo "unexpected success: $*" >&2
        exit 1
    fi
    test -s "$d/error"
}
build/cvmscan < tests/keywords.c > "$d/tokens"
test "$(awk '$2=="kw"{print $3}' "$d/tokens" | sort -u | wc -l)" -eq 32
build/cvmparse < "$d/tokens" > "$d/tree"
./cvmcc -S tests/keywords.c -o "$d/driver.tree"
cmp "$d/tree" "$d/driver.tree"
reject ./cvmcc tests/keywords.c -o "$d/unsupported"
grep -q 'floating point' "$d/error"
echo 'PASS all 32 keywords, standalone scanner and parser'
./cvmcc -c examples/counter/main.c -o "$d/main.cvo"
./cvmcc -c examples/counter/counter.c -o "$d/counter.cvo"
build/cvmld "$d/main.cvo" "$d/counter.cvo" > "$d/counter.cvm"
test "$(./cvm "$d/counter.cvm")" = 'counter ok'
./cvmcc examples/counter/main.c "$d/counter.cvo" -o "$d/mixed.cvm"
cmp "$d/mixed.cvm" "$d/counter.cvm"
reject build/cvmld "$d/main.cvo"
grep -q 'undefined symbol' "$d/error"
reject build/cvmld "$d/main.cvo" "$d/main.cvo"
grep -q 'duplicate symbol' "$d/error"
echo 'PASS external calls, shared data, private statics and linker errors'
./cvmcc examples/primes.c -o "$d/primes.cvm"
test "$(./cvm "$d/primes.cvm")" = "$(printf 'Primes through 50\n2\n3\n5\n7\n11\n13\n17\n19\n23\n29\n31\n37\n41\n43\n47')"
./cvmcc examples/vm/port.c -o "$d/program.cvm"
./cvm "$d/program.cvm"
reject ./cvmcc tests/invalid/expression.c -o "$d/program.cvm"
./cvm "$d/program.cvm"
echo 'PASS arithmetic precedence, control flow, data layout and syntax errors'
od -An -v -tu1 "$d/counter.cvm" | awk '{for(i=1;i<=NF;i++) print $i ","}' > "$d/counter.inc"
${CC:-cc} -std=c89 -pedantic-errors -Isrc -I"$d" tests/embedded.c src/core.c -o "$d/embedded"
"$d/embedded"
echo 'PASS embedded callback, read-only image and register budget'

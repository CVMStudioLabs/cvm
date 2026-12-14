#!/bin/sh
set -eu
d=$(mktemp -d build/pipeline.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
reject() {
    if "$@" > "$d/bad" 2> "$d/error"; then
        echo "unexpected success: $*" >&2
        exit 1
    fi
    test -s "$d/error"
}
bin/cvmscan < tests/keywords.c > "$d/tokens"
test "$(awk '$2=="kw"{print $3}' "$d/tokens" | sort -u | wc -l)" -eq 32
bin/cvmparse < "$d/tokens" > "$d/tree"
bin/cvmcc -S tests/keywords.c -o "$d/driver.tree"
cmp "$d/tree" "$d/driver.tree"
reject bin/cvmcc tests/keywords.c -o "$d/unsupported"
grep -q 'floating point' "$d/error"
echo 'PASS all 32 keywords, standalone scanner and parser'
bin/cvmcc -c examples/counter/main.c -o "$d/main.cvo"
bin/cvmcc -c examples/counter/counter.c -o "$d/counter.cvo"
bin/cvmld "$d/main.cvo" "$d/counter.cvo" > "$d/counter.cvm"
test "$(bin/cvm "$d/counter.cvm")" = 'counter ok'
bin/cvmcc examples/counter/main.c "$d/counter.cvo" -o "$d/mixed.cvm"
cmp "$d/mixed.cvm" "$d/counter.cvm"
reject bin/cvmld "$d/main.cvo"
grep -q 'undefined symbol' "$d/error"
reject bin/cvmld "$d/main.cvo" "$d/main.cvo"
grep -q 'duplicate symbol' "$d/error"
echo 'PASS external calls, shared data, private statics and linker errors'
bin/cvmcc examples/primes.c -o "$d/primes.cvm"
test "$(bin/cvm "$d/primes.cvm")" = "$(printf 'Primes through 50\n2\n3\n5\n7\n11\n13\n17\n19\n23\n29\n31\n37\n41\n43\n47')"
bin/cvmcc examples/vm/port.c -o "$d/program.cvm"
bin/cvm "$d/program.cvm"
reject bin/cvmcc tests/invalid/expression.c -o "$d/program.cvm"
bin/cvm "$d/program.cvm"
echo 'PASS arithmetic precedence, control flow, data layout and syntax errors'
od -An -v -tu1 "$d/counter.cvm" | awk '{for(i=1;i<=NF;i++) print $i ","}' > "$d/counter.inc"
${CC:-cc} -std=c89 -pedantic-errors -Isrc -I"$d" tests/embedded.c src/core.c -o "$d/embedded"
"$d/embedded"
echo 'PASS embedded callback, read-only image and register budget'

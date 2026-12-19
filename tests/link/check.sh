#!/bin/sh
# Use the actual driver, object format, archive selection and three linker passes.
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/link.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
src=tests/link
reject() {
    if "$@" >"$d/out" 2>"$d/err"; then
        echo "unexpected success: $*" >&2
        exit 1
    fi
    cat "$d/err"
}
expect() {
    grep -Fq "$1" "$d/err"
}
case "$1" in
call_O0|call_O1|call_O2|call_legacy)
    case "$1" in
    call_O0) set -- -g -O0 ;;
    call_O1) set -- -g -O1 ;;
    call_O2) set -- -O2 ;;
    call_legacy) set -- -mcvm1 ;;
    esac
    reject bin/cvmcc "$@" "$src/call.c" -o "$d/test.cvm"
    expect "$src/call.c:7:9: error: undefined symbol: missing"
    test ! -f "$d/test.cvm" ;;
functions)
    reject bin/cvmcc "$src/first.c" "$src/second.c" -o "$d/test.cvm"
    expect "$src/second.c:2:5: error: duplicate symbol: shared"
    expect "$src/first.c:3:1: note: previous definition of shared" ;;
globals)
    reject bin/cvmcc "$src/storage.c" "$src/again.c" -o "$d/test.cvm"
    expect "$src/again.c:1:5: error: duplicate symbol: shared"
    expect "$src/storage.c:2:5: note: previous definition of shared" ;;
initializer)
    reject bin/cvmcc "$src/initializer.c" -o "$d/test.cvm"
    expect "$src/initializer.c:3:6: error: undefined symbol: missing_data" ;;
data)
    reject bin/cvmcc "$src/data.c" -o "$d/test.cvm"
    expect "$src/data.c:4:12: error: undefined symbol: missing_data" ;;
macro)
    reject bin/cvmcc "$src/include.c" -o "$d/test.cvm"
    expect "$src/header.h:5:12: error: undefined symbol: missing" ;;
jump)
    reject bin/cvmcc "$src/jump.c" -o "$d/test.cvm"
    expect "$src/jump.c:4:9: error: undefined symbol:" ;;
archive)
    cp "$src/member.c" "$d/selected member.c"
    bin/cvmcc -c "$d/selected member.c" -o "$d/member.cvo"
    bin/cvmcc -c "$src/storage.c" -o "$d/unused.cvo"
    bin/cvmar "$d/lib.cva" "$d/unused.cvo" "$d/member.cvo"
    rm "$d/selected member.c"
    reject bin/cvmcc --gc-sections "$src/entry.c" "$d/lib.cva" -o "$d/test.cvm"
    expect "$d/selected member.c:4:12: error: undefined symbol: absent" ;;
legacy_object)
    bin/cvmcc -c -fno-link-locations "$src/call.c" -o "$d/unit.cvo"
    reject bin/cvmld "$d/unit.cvo"
    expect "undefined symbol: missing (object line "
    ! grep -Fq 'call.c:' "$d/err" ;;
no_entry)
    reject bin/cvmcc "$src/storage.c" -o "$d/test.cvm"
    expect 'undefined symbol: main'
    ! grep -q 'storage.c:' "$d/err" ;;
image)
    bin/cvmcc -g "$src/first.c" -o "$d/mapped.cvm"
    bin/cvmcc -g -fno-link-locations "$src/first.c" -o "$d/plain.cvm"
    cmp "$d/mapped.cvm" "$d/plain.cvm"
    cmp "$d/mapped.cvmd" "$d/plain.cvmd" ;;
bad_record)
    printf 'CVO2\nG P 2 5 wrong.c\nG P 3 6 next.c\nL main\n' >"$d/bad.cvo"
    reject bin/cvmld "$d/bad.cvo"
    expect 'invalid symbol location' ;;
*) exit 2 ;;
esac

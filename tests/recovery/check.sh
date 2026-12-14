#!/bin/sh
set -eu
name=$1
driver=$2
export CVM_BINDIR=$3
unset CVM_MAX_ERRORS
tmp=$(mktemp -d "$3/../build/recovery.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
reject() {
    status=0
    "$@" > "$tmp/stdout" 2> "$tmp/stderr" || status=$?
    if [ "$status" -ne 1 ]; then
        cat "$tmp/stderr" >&2
        echo "expected status 1, got $status" >&2
        exit 1
    fi
}
case "$name" in
partial)
    "$3/cvmscan" < declarations.c > "$tmp/tokens"
    reject "$3/cvmparse" --partial < "$tmp/tokens"
    grep -qx 'CAST-ERROR1' "$tmp/stdout"
    grep -q ' error syntax$' "$tmp/stdout"
    grep -q ' id keep$' "$tmp/stdout"
    grep -q ' error expression$' "$tmp/stdout"
    mv "$tmp/stdout" "$tmp/tree"
    reject "$3/cvmgen" < "$tmp/tree"
    grep -q 'bad tree header' "$tmp/stderr"
    test ! -s "$tmp/stdout"
    ;;
standalone)
    "$3/cvmscan" < limit.c > "$tmp/tokens"
    reject "$3/cvmparse" --max-errors 2 < "$tmp/tokens"
    sed 's/^limit.c:/<stdin>:/' limit.err > "$tmp/expected"
    diff -u "$tmp/expected" "$tmp/stderr"
    test ! -s "$tmp/stdout"
    ;;
bad_limit)
    reject "$3/cvmparse" --max-errors 0 < /dev/null
    grep -q 'positive integer' "$tmp/stderr"
    ;;
*)
    if [ "$name" = limit ]; then export CVM_MAX_ERRORS=2; fi
    printf 'previous image\n' > "$tmp/previous"
    cp "$tmp/previous" "$tmp/result"
    reject "$driver" "$name.c" -o "$tmp/result"
    diff -u "$name.err" "$tmp/stderr"
    cmp "$tmp/previous" "$tmp/result"
    test ! -s "$tmp/stdout"
    ;;
esac

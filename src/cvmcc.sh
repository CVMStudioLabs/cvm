#!/bin/sh
set -eu
root=$(CDPATH='' cd "$(dirname "$0")/.." && pwd)
bin=${CVM_BINDIR:-$root/bin}
tmp=$(mktemp -d "$root/build/cvmcc.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
mode=link
case ${1-} in -E|-S|-c) mode=$1; shift;; esac
usage() { echo "usage: cvmcc [-E|-S|-c] input.c [more.c file.cvo ...] -o output" >&2; exit 2; }
[ "$#" -ge 3 ] || usage
n=0
while [ "$1" != "-o" ]; do
    [ "$#" -ge 3 ] || usage
    n=$((n+1))
    case "$1" in
    *.cvo) [ "$mode" = link ] || usage; cp "$1" "$tmp/$n.cvo";;
    *.c)
        "$bin/cvmpp" "$1" "$root/include" "$tmp/locations" > "$tmp/pre"
        if [ "$mode" != -E ]; then
            "$bin/cvmscan" < "$tmp/pre" > "$tmp/tok"
            "$bin/cvmparse" --locations "$tmp/locations" < "$tmp/tok" > "$tmp/tree"
            if [ "$mode" != -S ]; then
                "$bin/cvmgen" < "$tmp/tree" > "$tmp/$n.cvo"
            fi
        fi;;
    *) usage;;
    esac
    shift
done
[ "$#" = 2 ] && [ "$n" -gt 0 ] || usage
[ "$mode" = link ] || [ "$n" = 1 ] || usage
case $mode in
-E) file=pre;;
-S) file=tree;;
-c) file=1.cvo;;
link) "$bin/cvmld" "$tmp"/*.cvo > "$tmp/image"; file=image;;
esac
cp "$tmp/$file" "$2"

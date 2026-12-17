#!/bin/sh
set -eu
root=$(CDPATH='' cd "$(dirname "$0")/.." && pwd)
if [ "$#" = 1 ] && [ "$1" = --version ]; then
    exec "$root/bin/backend" --version
fi
if [ "$#" != 3 ] || [ "$2" != -o ]; then
    echo 'usage: cvmcc-llvm input.c -o output.cvm' >&2
    exit 2
fi
tmp=$(mktemp "$root/build/llvm.XXXXXXXX")
trap 'rm -f "$tmp"' EXIT
"$root/bin/clang" -target i386-unknown-none -std=c89 -pedantic-errors \
    -Wall -fno-builtin -nostdinc -I "$root/include" -O0 -emit-llvm -S -x c "$1" -o "$tmp"
"$root/bin/backend" "$tmp" "$3"

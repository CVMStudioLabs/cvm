#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/fixed.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
for opt in -O0 -O1 -O2; do
    bin/cvmcc "$opt" "examples/fixed/$1.c" -lfixed -o "$d/check.cvm"
    bin/cvm --verify "$d/check.cvm"
    bin/cvm "$d/check.cvm"
done

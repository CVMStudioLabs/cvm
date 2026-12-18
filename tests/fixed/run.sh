#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d build/fixed.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
source=examples/fixed/$1.c
if test -f "tests/fixed/$1.c"; then source=tests/fixed/$1.c; fi
for opt in -O0 -O1 -O2; do
    bin/cvmcc "$opt" -Ilibraries/fixed "$source" "-l${2:-fixed}" -o "$d/check.cvm"
    bin/cvm --verify "$d/check.cvm"
    bin/cvm "$d/check.cvm" >"$d/out"
    if test "$1" = math_scale; then
        # Each of the eleven math calls must cross the HAL boundary once.
        bin/cvm --profile "$d/check.cvm" >"$d/out" 2>"$d/profile"
        if test "${2:-fixed}" = fixed_hal; then
            grep -Fxq 'opcode NATIVE 11' "$d/profile"
        elif grep -q '^opcode NATIVE ' "$d/profile"; then
            exit 1
        fi
    fi
    if test "$1" = decimal; then test "$(cat "$d/out")" = 25.00; fi
    if test "$1" = temperature; then test "$(cat "$d/out")" = "23.75 74.75"; fi
done

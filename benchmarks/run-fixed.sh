#!/bin/sh
# Verify each full 32-bit guest checksum before reporting any timing.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/benchmarks
printf '%-12s %3s %10s %10s %14s %8s %8s %7s\n' workload opt median_ms bytes instructions regs stack_B frames
measure() {
    for level in 0 1 2; do
        image=build/benchmarks/$1-O$level.cvm
        bin/cvmcc "-O$level" --gc-sections "benchmarks/$1.c" -lfixed -o "$image"
        bin/cvm --verify --ram 32768 --registers 1024 --frames 128 "$image"
        printf '%-12s %3s ' "$1" "O$level"
        bin/cvmbench "$image" "$2"
    done
}
measure fixed 2031868658
measure fixed_math 3622231510

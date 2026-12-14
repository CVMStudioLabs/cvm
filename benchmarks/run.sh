#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/benchmarks
printf '%-12s %3s %10s %10s %14s %8s %8s %7s\n' workload opt median_ms bytes instructions regs stack_B frames
measure() {
    for level in 0 1 2; do
        image=build/benchmarks/$1-O$level.cvm
        bin/cvmcc "-O$level" "benchmarks/$1.c" -o "$image"
        printf '%-12s %3s ' "$1" "O$level"
        bin/cvmbench "$image" "$2"
    done
}
measure arithmetic 3544800801
measure array 3908553713
measure widths 4240633616
measure recursion 317811

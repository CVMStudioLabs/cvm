"""Compare checked CVM and Python workloads using process CPU time."""

import statistics
import subprocess
import sys
import time
from pathlib import Path


def arithmetic():
    x = 1
    for i in range(500000):
        x = (x * 1664525 + 1013904223) & 0xFFFFFFFF
    return x


def array():
    x = 1
    a = [0] * 256
    for i in range(250000):
        a[i & 255] += i
        x += a[(i + 3) & 255]
    return x & 0xFFFFFFFF


def array_wrap():
    x = 1
    a = [0] * 256
    for i in range(250000):
        a[i & 255] += i
        x = (x + a[(i + 3) & 255]) & 0xFFFFFFFF
    return x


def widths():
    total = 0
    for i in range(150000):
        byte = i & 255
        sample = (i & 32767) - 16000
        total += byte + sample
    return total & 0xFFFFFFFF


def widths_wrap():
    total = 0
    for i in range(150000):
        byte = i & 255
        sample = (i & 32767) - 16000
        total = (total + byte + sample) & 0xFFFFFFFF
    return total


def fib(n):
    return n if n < 2 else fib(n - 1) + fib(n - 2)


def recursion():
    return fib(28)


WORKLOADS = [
    ("arithmetic", 3544800801, [arithmetic]),
    ("array", 3908553713, [array, array_wrap]),
    ("widths", 4240633616, [widths, widths_wrap]),
    ("recursion", 317811, [recursion]),
]


def python_time(fn, expected):
    times = []
    for i in range(7):
        start = time.process_time_ns()
        result = fn()
        ms = (time.process_time_ns() - start) / 1e6
        if result != expected:
            raise ValueError((fn.__name__, result, expected))
        if i >= 2:
            times.append(ms)
    return statistics.median(times)


def run():
    directory = Path("build/benchmarks")
    directory.mkdir(parents=True, exist_ok=True)
    print(sys.version)
    print(f"{'workload':12} {'variant':12} {'CVM_ms':>9} {'Python_ms':>10} {'Python/CVM':>11}")
    for name, expected, functions in WORKLOADS:
        image = directory / (name + "-O2.cvm")
        subprocess.run(
            ["bin/cvmcc", "-O2", "benchmarks/" + name + ".c", "-o", image],
            check=True,
        )
        samples = {fn: [] for fn in [None] + functions}
        order = list(samples)
        for _ in range(5):
            for fn in order:
                if fn is None:
                    output = subprocess.check_output(["bin/cvmbench", image, str(expected)])
                    ms = float(output.split()[0])
                else:
                    ms = python_time(fn, expected)
                samples[fn].append(ms)
            order = order[1:] + order[:1]
        base = statistics.median(samples[None])
        if not base:
            raise RuntimeError("CVM workload too short for the host timer")
        for fn in functions:
            ms = statistics.median(samples[fn])
            print(f"{name:12} {fn.__name__:12} {base:9.3f} {ms:10.3f} {ms/base:11.2f}", flush=True)


if __name__ == "__main__":
    run()

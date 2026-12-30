"""Compare checked CVM and Python workloads using process CPU time."""

import argparse
import statistics
import subprocess
import sys
import tempfile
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


def matrix():
    cells = [[0] * 16 for _ in range(16)]
    total = 0
    for _ in range(500):
        for row in range(16):
            for col in range(16):
                cells[row][col] += row + col
                total += cells[row][col]
    return total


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


def registers():
    x = 1
    for i in range(1, 250001):
        x = (x * i + i) & 0xFFFFFFFF
    return x


def sum_chain(n):
    return 0 if not n else n + sum_chain(n - 1)


def calls():
    total = 0
    for i in range(20000):
        total += sum_chain(16)
    return total


def bias():
    return 3


def twice(x):
    return x * 2


def combine(x, y):
    return x + y


def nested():
    total = 0
    for i in range(30000):
        total += combine(twice(i), bias())
    return total


def gcd():
    total = 0
    for i in range(1, 40001):
        a, b = 65535, i
        while b:
            r = a % b
            a = b
            b = r
        total += a
    return total


def branches():
    sample = 1
    total = 0
    for i in range(250000):
        sample = sample * 17 % 65521
        if sample < 20000:
            total += 1
        elif sample < 40000:
            total += 3
        else:
            total += 7
    return total


HERE = Path(__file__).resolve().parent
BIN = HERE.parent / "bin"
EXPECTED = dict(line.split() for line in (HERE / "workloads.txt").read_text().splitlines())
WORKLOADS = {fn.__name__: fn for fn in
             (arithmetic, registers, array, matrix, widths, branches, gcd, calls, nested, recursion)}
WRAPPED = {"array": array_wrap, "widths": widths_wrap}
LEVELS = ("-O0", "-O1", "-O2")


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


def commands(name, directory, identical):
    """Build once per language and level. Time only execution in each child."""
    for language, suffix in (("C", "c"), ("BASIC", "bas")):
        source = HERE / f"{name}.{suffix}"
        libraries = ["-lguest"] if suffix == "bas" and name in ("array", "matrix") else []
        seen = {}
        for level in LEVELS:
            image = directory / f"{name}-{suffix}{level}.cvm"
            subprocess.run([BIN / "cvmcc", level, source, *libraries, "-o", image], check=True)
            first = seen.setdefault(image.read_bytes(), level)
            if first != level:
                identical[language, level] = first
            yield (language, level), [BIN / "cvmbench", image, EXPECTED[name]]
    # Ignore PYTHONOPTIMIZE so normal and -O runs remain distinct.
    for variant in (["Python", "Py_wrap"] if name in WRAPPED else ["Python"]):
        for mode, flags in (("normal", []), ("-O", ["-O"])):
            yield (variant, mode), [sys.executable, "-E", *flags, Path(__file__).resolve(),
                                    "--workload", name, "--worker", variant]


def compare(name, directory, trials):
    identical = {}
    jobs = list(commands(name, directory, identical))
    samples = {key: [] for key, _ in jobs}
    for _ in range(trials):
        for key, command in jobs:
            fields = subprocess.check_output(command, text=True).split()
            samples[key].append(float(fields[0]))
        jobs = jobs[1:] + jobs[:1]
    times = {key: statistics.median(values) for key, values in samples.items()}
    for (language, mode), ms in times.items():
        guest = mode in LEVELS
        baseline = times[language, "-O0" if guest else "normal"]
        reference = times["Python", "normal"]
        gain = f"{baseline/ms:.2f}" if ms and baseline else "n/a"
        ratio = f"{reference/ms:.2f}" if ms and reference else "n/a"
        same = identical.get((language, mode), "")
        print(f"{name:12} {language:8} {mode:6} {ms:10.3f} {gain:>9} {ratio:>10} {same:>10}".rstrip(), flush=True)


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workload", choices=WORKLOADS)
    parser.add_argument("--trials", type=int, default=5)
    parser.add_argument("--worker", choices=("Python", "Py_wrap"), help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.trials < 1:
        parser.error("trials must be positive")
    if args.worker:
        functions = WRAPPED if args.worker == "Py_wrap" else WORKLOADS
        print(python_time(functions[args.workload], int(EXPECTED[args.workload])))
        return
    print(sys.version)
    print("workload     language mode      CPU_ms    base/x   Python/x same_image")
    with tempfile.TemporaryDirectory() as directory:
        for name in ([args.workload] if args.workload else WORKLOADS):
            compare(name, Path(directory), args.trials)


if __name__ == "__main__":
    run()

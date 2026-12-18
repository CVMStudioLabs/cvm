"""Compare VM output against independent integer and real reference values."""
import math
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
LOW, HIGH = -(1 << 31), (1 << 31) - 1
NAMES = ('add sub mul div mod rescale floor ceil round sqrt hypot lerp map '
         'sin cos tan atan atan2 log log10 exp pow min max clamp').split()


def nearest(n, d):
    """Round a rational number to nearest, with ties away from zero."""
    magnitude = (2 * abs(n) + abs(d)) // (2 * abs(d))
    return -magnitude if (n < 0) != (d < 0) else magnitude


def root(n):
    i = math.isqrt(n)
    return i + (n - i * i > i)


def exact(group):
    rng = random.Random(2350)
    if group == 'integer_powers':
        for q in (0, 4, 8, 12, 16, 20, 24):
            for base in (-34, -3, -2, -1, 1, 2, 3, 34):
                for exponent in (2, 3, 6, 7, 31, 32, 63):
                    yield 'pow', q, (base << q, exponent << q), (base ** exponent) << q
        return
    for q in range(32):
        unit = 1 << q
        edges = [LOW, LOW + 1, -unit, -1, 0, 1, min(unit, HIGH), HIGH - 1, HIGH]
        for i in range(21):
            a, b, c, d, e = [rng.randint(LOW, HIGH) for _ in range(5)]
            if i < len(edges):
                a, b, c = edges[i], edges[-1-i], edges[(i + 2) % len(edges)]
            if not b:
                b = -1
            if group == 'arithmetic':
                yield 'add', q, (a, b), a + b
                yield 'sub', q, (a, b), a - b
                yield 'mul', q, (a, b), nearest(a*b, unit)
                yield 'div', q, (a, b), nearest(a*unit, b)
                yield 'mod', q, (a, b), (abs(a) % abs(b)) * (-1 if a < 0 else 1)
            elif group == 'scaling':
                target = rng.randrange(32)
                yield 'rescale', q, (a, 0, target), nearest(a << target, unit)
                yield 'floor', q, (a,), a // unit * unit
                yield 'ceil', q, (a,), -(-a // unit) * unit
                yield 'round', q, (a,), nearest(a, unit) * unit
            elif group == 'geometry':
                yield 'sqrt', q, (a & HIGH,), root((a & HIGH) * unit)
                yield 'hypot', q, (a, b), root(a*a + b*b)
                yield 'lerp', q, (a, b, c), nearest(a*unit + (b-a)*c, unit)
                if b != c:
                    yield 'map', q, (a, b, c, d, e), nearest(d*(c-b) + (e-d)*(a-b), c-b)
            else:
                raise ValueError(group)


def functions(group):
    # Measure Q16.16 errors in units of the last place in the returned word.
    unit = 65536
    for i in range(-128, 129):
        x = i * 4096
        real = x / unit
        if group == 'angles':
            for name in ('sin', 'cos', 'atan'):
                yield name, (x,), getattr(math, name)(real), 1
            if abs(math.cos(real)) >= 0.25:
                yield 'tan', (x,), math.tan(real), 1
            for y in (-65536, 65536):
                yield 'atan2', (y, x), math.atan2(y, x), 1
        else:
            yield 'exp', (x,), math.exp(real), 8
            if x > 0:
                yield 'log', (x,), math.log(real), 1
                yield 'log10', (x,), math.log10(real), 1
                yield 'pow', (x, 98304), real ** 1.5, 1


def parity_vectors():
    """Stress native word conversions, rounding, range reduction and status."""
    rng = random.Random(24)
    for q in [*range(32), 32, 255]:
        for a in [LOW, LOW+1, -1, 0, 1, HIGH, *(rng.randint(LOW, HIGH) for _ in range(6))]:
            b, c, d, e = [rng.randint(LOW, HIGH) for _ in range(4)]
            for name in NAMES[9:]:
                for mode in range(3):
                    yield name, mode, q, (a, b, c, d, e)


def vectors(group):
    if group in ('angles', 'functions'):
        for name, args, value, tolerance in functions(group):
            yield name, 0, 16, args, round(value * 65536), 0, tolerance
        return
    for name, q, args, raw in exact(group):
        overflow = int(raw < LOW or raw > HIGH)
        for mode in range(3):
            value = raw
            if overflow:
                value = (max(LOW, min(HIGH, raw)), 0, (raw - LOW) % (1 << 32) + LOW)[mode]
            yield name, mode, q, args, value, overflow, 0


def check(group):
    cases = list(parity_vectors() if group == "parity" else vectors(group))
    payload = b''.join(struct.pack('<BBB5i', NAMES.index(name), mode, q, *args,
                                   *([0] * (5-len(args))))
                       for name, mode, q, args, *_ in cases)
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as tmp:
        image = Path(tmp)/'vectors.cvm'
        def run(library):
            subprocess.run([ROOT/'bin/cvmcc', ROOT/'tests/fixed/vectors.c', library,
                            '-o', image], check=True)
            return subprocess.check_output([ROOT/'bin/cvm', image], input=payload)

        out = run('-lfixed')
        accelerated = run('-lfixed_hal')
        if out != accelerated:
            for i, case in enumerate(cases):
                part = slice(8*i, 8*i+8)
                if out[part] != accelerated[part]:
                    raise AssertionError((case, out[part].hex(), accelerated[part].hex()))
            raise AssertionError('extra HAL output')
    if len(out) != 8 * len(cases):
        raise AssertionError((len(out), len(cases)))
    if group == "parity":
        print(len(cases), "result and status pairs match")
        return
    worst = {}
    for case, (got, flags) in zip(cases, struct.iter_unpack('<iI', out)):
        name, mode, q, args, expected, status, tolerance = case
        error = abs(got - expected)
        if flags != status or error > tolerance:
            raise AssertionError((name, mode, q, args, expected, status, got, flags))
        worst[name] = max(worst.get(name, 0), error)
    print(len(cases), 'vectors, maximum absolute word error', worst)


if __name__ == '__main__':
    check(sys.argv[1])

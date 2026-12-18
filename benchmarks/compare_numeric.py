"""Compare portable and HAL fixed point, bounded integer shortcuts and reals."""
import argparse
import math
from pathlib import Path
import random
import statistics
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / 'bin'
SOURCES = ROOT / 'benchmarks'
# Exact Q16.16 sums of 4,000 alternating inputs. Each pair uses 3 and 6.
OPS = {'addition': ('fx_add', 12), 'multiply': ('fx_mul', 13.5),
       'divide': ('fx_div', 6), 'lerp': ('fx_lerp', 9.75)}
SWEEPS = ('circular', 'growth', 'vector')
CHECKSUM = {'sensor': 2031868658, 'math': 3622231510, 'circular': 1427627387,
            'growth': 3575957187, 'vector': 3635222724}
FORMATS = {'fixed': 'i', 'fixed_hal': 'i', 'inline': 'i', 'float': 'f', 'double': 'd'}


def reference(work):
    if work == 'sensor':
        value = 0.0
        for i in range(2000):
            reading = ((17*i % 1800) - 640) / 16
            value += (reading * 9 / 5 + 32 - value) / 4
            yield value
    elif work in SWEEPS:
        for i in range(-64, 64):
            x = i / 64
            a = x + 1.5
            if work == 'circular':
                yield from (math.sin(x), math.cos(x), math.tan(x),
                            math.atan(x), math.atan2(1, x))
            elif work == 'growth':
                yield from (math.exp(x), math.log(a), math.log10(a), a ** 1.5)
            else:
                yield from (math.sqrt(a), math.hypot(x, 1), -3*x, min(x, .25),
                            max(x, -.25), min(.25, max(-.25, x)))
    else:
        for i in range(-100, 100):
            angle = i / 16
            yield math.log(2 + math.cos(angle)) + math.sin(angle)


def validate(work, mode, trace):
    """Check every unquantized result, then derive the expected timed checksum."""
    fmt = '<' + FORMATS[mode]
    expected = list(reference(work))
    if len(trace) != len(expected) * struct.calcsize(fmt):
        raise ValueError(f'{work}/{mode}: truncated or extra trace data')
    limit = {'double': 1e-12, 'float': 4e-5 if work == 'sensor' else 1e-6,
             'inline': 5e-5}.get(mode, 3e-5)
    checksum = 0
    worst = 0
    for i, ((raw,), target) in enumerate(zip(struct.iter_unpack(fmt, trace), expected)):
        actual = raw / 65536 if fmt == '<i' else raw
        error = abs(target - actual)
        if not math.isfinite(actual) or error > limit:
            raise ValueError(f'{work}/{mode} sample {i}: got {actual}, expected {target}')
        worst = max(error, worst)
        checksum = (checksum * 33 + int(actual * 65536)) & 0xffffffff
    if mode in ('fixed', 'fixed_hal') and checksum != CHECKSUM[work]:
        raise ValueError(f'{work}/{mode}: unexpected fixed checksum {checksum}')
    return checksum, worst


def prepare(folder, work, mode):
    library = mode in ('fixed', 'fixed_hal')
    flags = ['-O2', '--gc-sections']
    if library:
        flags.extend(['-DLIBRARY', '-l' + mode])
    elif mode == 'inline':
        flags.append('-DINLINE_Q')
    else:
        flags.extend(['-DSINGLE' if mode == 'float' else '-DDOUBLE', '-lm'])
    if work in OPS:
        op, pair = OPS[work]
        flags.extend(['-D' + work.upper(), '-DOP=' + op])
        source = 'numeric/arithmetic.c'
    elif work in SWEEPS:
        flags.append('-D' + work.upper())
        source = 'numeric/sweep.c'
    elif library:
        source = 'fixed.c' if work == 'sensor' else 'fixed_math.c'
    else:
        source = 'numeric/' + work + '.c'
    image = folder / f'{work}-{mode}.cvm'
    compile_image = [BIN/'cvmcc', *flags, SOURCES/source, '-o', image]
    if work in OPS:
        checksum, worst = int(pair * 2000 * 65536), 0
    else:
        subprocess.run([*compile_image, '-DTRACE'], check=True)
        checksum, worst = validate(work, mode, subprocess.check_output([BIN/'cvm', image]))
    subprocess.run(compile_image, check=True)
    subprocess.run([BIN/'cvm', '--verify', '--ram', '32768', '--registers', '1024',
                    '--frames', '128', image], check=True)
    return image, checksum, worst


def compare(folder, workloads, trials):
    floating = subprocess.check_output([BIN/'cvm', '--float-support'], text=True).strip()
    if floating == 'disabled':
        print('Floating services disabled. Running integer variants only.')
    elif floating != 'enabled':
        raise ValueError('Unknown floating capability')
    jobs = {}
    for work in workloads:
        for mode, fmt in FORMATS.items():
            if mode == 'inline' and work not in OPS and work != 'sensor':
                continue
            if floating == 'disabled' and fmt != 'i':
                continue
            jobs[work, mode] = prepare(folder, work, mode)
    timings = {key: [] for key in jobs}
    profiles = {}
    order = list(jobs)
    for trial in range(trials):
        random.Random(trial).shuffle(order)
        for key in order:
            image, checksum, _ = jobs[key]
            line = subprocess.check_output([BIN/'cvmbench', '--numeric', image, str(checksum)],
                                           text=True)
            ms, size, count, regs, stack, frames = line.split()
            timings[key].append(float(ms))
            profiles[key] = tuple(map(int, (size, count, regs, stack, frames)))
    print('workload   variant      median_ms speedup   bytes  instructions  regs stack_B frames  max_error')
    for key, (_, _, error) in jobs.items():
        work, mode = key
        ms = statistics.median(timings[key])
        base = statistics.median(timings[work, 'fixed'])
        ratio = f'{base/ms:.2f}x' if ms else 'n/a'
        size, count, regs, stack, frames = profiles[key]
        print(f'{work:10} {mode:11} {ms:10.3f} {ratio:>7} {size:7} {count:13} '
              f'{regs:5} {stack:7} {frames:6} {error:10.3g}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--workload', choices=[*OPS, *CHECKSUM])
    parser.add_argument('--trials', choices=range(1, 10), type=int, default=3)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as tmp:
        compare(Path(tmp), [args.workload] if args.workload else [*OPS, *CHECKSUM], args.trials)

#!/usr/bin/env python3
"""Compare two Pico 2 benchmark logs with matching guest images."""
import argparse
from pathlib import Path
import re
from statistics import median


def read_log(path):
    """Keep the CPU label and verify each reported median against the timed trials."""
    lines = path.read_text().splitlines()
    if len(lines) < 3 or not lines[1].startswith('workload language level median_ms '):
        raise ValueError(f'{path}: expected output from benchmarks/pico2.py')
    info = lines[0].split()
    if len(info) < 4 or info[0] != 'CVM' or info[2] != 'pico2':
        raise ValueError(f'{path}: missing Pico 2 identity')
    results = {}
    for line in lines[2:]:
        fields = line.split()
        key = tuple(fields[:3])
        if (len(fields) < 7 or key in results or not re.fullmatch('[0-9a-f]{64}', fields[-1])
                or not all(t.isdigit() for t in fields[4:-1])):
            raise ValueError(f'{path}: invalid or repeated row {line}')
        ms = median(map(int, fields[5:-1]))
        if float(fields[3]) != ms or not ms:
            raise ValueError(f'{path}: incorrect or zero median for {key}')
        results[key] = ms, fields[-1]
    return info[3], results


def compare(before, after):
    """Pair by workload, frontend and optimization level, independent of order."""
    left, old = read_log(before)
    right, new = read_log(after)
    if old.keys() != new.keys():
        raise ValueError('Different workload sets, languages or optimization levels')
    lines = [f'workload language level before_ms({left}) after_ms({right}) time_saved']
    for key, (baseline, digest) in old.items():
        current, other = new[key]
        if digest != other:
            raise ValueError(f'Different guest images for {key}')
        saving = (baseline - current) / baseline
        lines.append(f'{" ".join(key)} {baseline} {current} {saving:+.1%}')
    return '\n'.join(lines)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    args = parser.parse_args()
    try:
        print(compare(args.before, args.after))
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

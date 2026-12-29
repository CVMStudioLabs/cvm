"""Compare two cvmbench binaries on identical, freshly compiled bytecode."""
import argparse
from pathlib import Path
from statistics import median
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CASES = dict(line.split() for line in (ROOT/'benchmarks/workloads.txt').read_text().splitlines())


def compare(image, expected, runners, trials):
    """Alternate runner order and require identical non-timing columns."""
    profile = None
    times = [[] for _ in runners]
    for trial in range(trials):
        order = list(enumerate(runners))
        if trial % 2:
            order.reverse()
        for index, runner in order:
            row = subprocess.check_output([runner, image, expected], text=True).split()
            if len(row) != 6 or (profile is not None and row[1:] != profile):
                raise ValueError(f'{image.name}: unexpected benchmark profile {row[1:]} vs {profile}')
            profile = row[1:]
            times[index].append(float(row[0]))
    return [median(samples) for samples in times]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, help='saved cvmbench executable')
    parser.add_argument('--workload', choices=CASES)
    parser.add_argument('--trials', type=int, default=6)
    args = parser.parse_args()
    if args.trials < 1:
        parser.error('trials must be positive')
    runners = [ROOT/'bin/cvmbench']
    if args.baseline:
        runners.insert(0, args.baseline.resolve())
    print('workload     opt   ' + ('base_ms    new_ms  time_saved' if args.baseline else 'median_ms'))
    with tempfile.TemporaryDirectory() as temp:
        for name in ([args.workload] if args.workload else CASES):
            for level in ('O0', 'O1', 'O2'):
                image = Path(temp)/f'{name}-{level}.cvm'
                subprocess.run([ROOT/'bin/cvmcc', '-'+level, ROOT/f'benchmarks/{name}.c',
                                '-o', image], check=True)
                times = compare(image, CASES[name], runners, args.trials)
                line = f'{name:12} {level} ' + ' '.join(f'{ms:9.3f}' for ms in times)
                if args.baseline:
                    line += f' {1-times[1]/times[0]:+10.1%}' if times[0] else '        n/a'
                print(line, flush=True)


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""Time checked VM workloads in RAM on a physical Pico 2 using the guest clock."""

import argparse
import hashlib
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
BIN = HERE.parent / 'bin'
sys.path.insert(0, str(BIN))
from studio_monitor_client import Client, MonitorError

CASES = dict(line.split() for line in (HERE / 'workloads.txt').read_text().splitlines())


def timed_source(source):
    """Wrap the workload so loading, startup and printing fall outside the interval."""
    text = source.read_text()
    if source.suffix == '.c':
        signature, replacement = 'int main(void)', 'int workload(void)'
        text = '#include <hal/timer.h>\n#include <stdio.h>\n' + text
        wrapper = r'''
int main(void) {
 unsigned int t=millis();
 int r=workload();
 unsigned int elapsed=millis()-t;
 printf("%u\n",elapsed);
 return r;
}
'''
    else:
        signature, replacement = 'FUNCTION main()', 'FUNCTION workload()'
        wrapper = '''
FUNCTION main()
 DIM t = MILLIS()
 DIM answer = workload()
 DIM elapsed = MILLIS() - t
 PRINT elapsed
 RETURN answer
END FUNCTION
'''
    if text.count(signature) != 1:
        raise ValueError(f'{source}: expected one {signature}')
    return text.replace(signature, replacement) + wrapper


def compile_cases(folder, names, levels):
    """Build fresh images before taking the USB port."""
    for level in levels:
        for name in names:
            for suffix in ('c', 'bas'):
                source = HERE / f'{name}.{suffix}'
                if not source.exists():
                    continue
                wrapper = folder / source.name
                wrapper.write_text(timed_source(source))
                image = folder / f'{name}-{suffix}-{level}.cvm'
                subprocess.run([BIN / 'cvmcc', '-O' + level, wrapper, '-lguest',
                                '-o', image], check=True)
                yield name, suffix, level, image.read_bytes()


def checked_time(status, output, expected):
    """Check the complete guest word even if the host only has 8-bit exit codes."""
    fields = dict(token.split('=', 1) for token in status.split() if '=' in token)
    if (not status.startswith('halted ') or fields.get('dropped') != '0'
            or fields.get('result') != str(expected) or not output.strip().isdigit()):
        raise ValueError(f'Expected {expected}, got {status!r} and {output!r}')
    return int(output)


def measure(client, data, expected):
    """Stage one fresh copy and poll at a fixed cadence during execution."""
    name = client.upload(data, ram=True)
    client.request('RUN', name)
    deadline = time.monotonic() + 120
    while True:
        time.sleep(.05)
        status = client.request('STATUS')
        if not status.startswith('running '):
            return checked_time(status, client.read(), expected)
        if time.monotonic() >= deadline:
            client.request('STOP')
            raise MonitorError('Benchmark exceeded two minutes')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True, help='USB serial port (replaces the RAM image)')
    parser.add_argument('--cpu', required=True, choices=['Hazard3', 'Cortex-M33'])
    parser.add_argument('--workload', choices=CASES, action='append')
    parser.add_argument('--level', choices=['0', '1', '2'], action='append')
    parser.add_argument('--trials', type=int, default=3)
    args = parser.parse_args()
    if args.trials < 1:
        parser.error('At least one trial is required')
    with tempfile.TemporaryDirectory() as temp:
        jobs = list(compile_cases(Path(temp), args.workload or CASES, args.level or ['2', '0']))
    with Client(BIN, None, port=args.port) as client:
        info = client.request('INFO')
        print(info, flush=True)
        if info.split()[3:4] != [args.cpu]:
            parser.error('Unexpected processor. Check the board and installed monitor.')
        if client.request('STATUS').split()[0] in ('running', 'paused'):
            parser.error('Stop the current application first.')
        before = client.request('DIR')
        print('workload language level median_ms warmup_ms trials_ms... sha256', flush=True)
        for name, suffix, level, data in jobs:
            samples = [measure(client, data, CASES[name]) for _ in range(args.trials + 1)]
            print(name, suffix, level, statistics.median(samples[1:]), *samples,
                  hashlib.sha256(data).hexdigest(), flush=True)
        if client.request('DIR') != before:
            raise MonitorError('Installed application listing changed')


if __name__ == '__main__':
    try:
        main()
    except (MonitorError, OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))

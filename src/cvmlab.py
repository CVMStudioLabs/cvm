#!/usr/bin/env python3
"""Optional offline catalog and launch commands for the C89 simulation tools."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

from cvmproject import BIN, SDK, VERSION, catalog, project, render_oled, require


def show(path):
    header = b'P4\n128 64\n'
    with path.open('rb') as stream:
        frame = 0
        while True:
            mark = stream.read(len(header))
            if not mark:
                break
            pixels = stream.read(1024)
            require(mark == header and len(pixels) == 1024, 'invalid frame')
            frame += 1
            print('Frame', frame)
            print(render_oled(pixels))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--version', action='version', version='CVM ' + VERSION)
    parser.add_argument('action', choices=['list', 'check', 'run', 'debug', 'show'])
    parser.add_argument('project', nargs='?', default='thermometer',
                        help='thermometer, weather, a device ID, or a local project JSON file')
    parser.add_argument('--catalog', type=Path, default=SDK, help='SDK data directory')
    args = parser.parse_args()
    args.catalog = args.catalog.resolve()
    entries = catalog(args.catalog)
    if args.action == 'list':
        for key, item in entries.items():
            address = '0x3d or 0x3c' if key == 'ssd1306' else hex(item['address'])
            print('%s %s  %s  %s  [simulation only]' %
                  (key, item['version'], address, item['name']))
        return 0
    plan = project(args.project, entries, args.catalog)
    require(args.action != 'debug' or plan.debuggable, 'Select a Debug build first')
    with tempfile.TemporaryDirectory(prefix='cvmlab-') as work:
        image = str(Path(work) / 'project.cvm')
        subprocess.run(plan.compile(image), check=True)
        cmd = [BIN/'cvm', *plan.options]
        subprocess.run(cmd + ['--verify', image], check=True)
        if args.action == 'check':
            return 0
        if args.action == 'debug':
            return subprocess.call([BIN/'cvmdbg', '--tui', *plan.options, image])
        frames = Path(work) / 'frames.pbm'
        if args.action == 'show':
            require('ssd1306' in plan.devices, 'project has no display')
            cmd.extend(['--capture', str(frames)])
        status = subprocess.call(cmd + [image])
        if not status and args.action == 'show':
            show(frames)
        return status


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (ValueError, TypeError, OSError, RecursionError, subprocess.CalledProcessError) as error:
        print('cvmlab:', error, file=sys.stderr)
        sys.exit(2)

#!/usr/bin/env python3
"""Optional offline catalog and launch commands for the C89 simulation tools."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

BIN = Path(__file__).resolve().parent
ROOT = BIN.parent
SDK = ROOT / 'share/cvm'
if not SDK.is_dir():
    SDK = ROOT

# Only the host can select executable models and switches. Manifests are data.
MODELS = {
    'emc2101': ('CvmSimEmc2101', 0x4c, 'sensors/emc2101.h', ['CVM_I2C_READ'],
                ['--emc2101', '23']),
    'ssd1306': ('CvmSimOled', 0x3c, 'displays/ssd1306.h', ['CVM_I2C_SEND'],
                ['--ssd1306']),
}
BOARDS = {'sim': {0, 5}, 'sim-feather': {2, 3, 7}, 'sim-pico2': {25},
          'sim-f446re': {5, 13}}
SERVICES = {'CVM_' + name for name in (
    'I2C_READ I2C_WRITE I2C_RECEIVE I2C_SEND GPIO_READ GPIO_CLEAR GPIO_SET '
    'GPIO_TOGGLE UART_WRITE MILLIS DELAY_MS SPI_TRANSFER EVENT_POLL '
    'HAL_VERSION HAL_AVAILABLE').split()}
TEMPERATURE = dict(id='temperature', unit='degC', min=-64, max=127, step=1)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique(pairs):
    result = {}
    for name, value in pairs:
        require(name not in result, 'duplicate field ' + name)
        result[name] = value
    return result


def read(path, fields):
    require(path.stat().st_size <= 16384, 'description too large')
    data = json.loads(path.read_text(encoding='utf-8'), object_pairs_hook=unique)
    require(isinstance(data, dict) and set(data) == set(fields.split()),
            'unexpected or missing fields in ' + str(path))
    require(type(data['schema']) is int and data['schema'] == 1, 'unsupported schema')
    return data


def inside(root, name, suffix):
    require(isinstance(name, str) and name.endswith(suffix) and
            not Path(name).is_absolute() and '..' not in Path(name).parts and
            not any(ord(c) < 32 for c in name), 'unsafe path')
    path = (root / name).resolve()
    require(root.resolve() in path.parents and path.is_file(), 'invalid file ' + name)
    return path


def catalog(root):
    entries = {}
    for path in sorted((root / 'libraries').glob('*/device.json')):
        item = read(inside(root, str(path.relative_to(root)), '.json'),
                    'schema id version name bus address requires header library '
                    'model inputs example hardware_verified')
        key = item['id']
        require(key in MODELS and path.parent.name == key and key not in entries,
                'unknown or duplicate model')
        model, address, header, services, _ = MODELS[key]
        require(item['model'] == model and item['bus'] == 'i2c' and
                type(item['address']) is int and item['address'] == address,
                'unsupported model or address for ' + key)
        require(item['version'] == '0.1.0' and item['requires'] == services and
                item['library'] == 'peripherals' and item['header'] == header,
                'unsupported driver, service or version for ' + key)
        require(item['hardware_verified'] is False and isinstance(item['name'], str)
                and item['name'].isprintable(), 'invalid device metadata')
        require(item['inputs'] == ([TEMPERATURE] if key == 'emc2101' else []),
                'incompatible controls')
        inside(root / 'include', header, '.h')
        inside(root, item['example'], '.c')
        entries[key] = item
    require(entries, 'empty device catalog')
    return entries


def project(name, entries, args):
    if name in entries:
        item = entries[name]
        base = args.catalog
        config = dict(board='sim-feather', source=item['example'], pins=[],
                      devices={name: item['version']}, requires=item['requires'], trace=None)
    else:
        path = SDK / 'examples/simulation/weather.json' if name == 'weather' else Path(name)
        base = path.resolve().parent
        config = read(path, 'schema board source devices requires pins trace')
    board = config['board']
    require(board in BOARDS, 'unknown simulation target')
    pins = set(BOARDS[board])
    require(isinstance(config['pins'], list), 'pins must be a list')
    for pin in config['pins']:
        require(type(pin) is int and 0 <= pin <= 31 and pin not in pins,
                'invalid or conflicting pin')
        pins.add(pin)
    available = SERVICES.copy()
    if board in ('sim', 'sim-f446re'):
        available.add('CVM_GPIO_GET')
    require(isinstance(config['requires'], list) and
            set(config['requires']) <= available, 'unavailable HAL service')
    options = ['--target', board]
    addresses = {0x50}
    require(isinstance(config['devices'], dict), 'devices must pin driver versions')
    for key, version in config['devices'].items():
        require(key in entries and version == entries[key]['version'],
                'missing device or incompatible version for ' + key)
        address = entries[key]['address']
        require(address not in addresses, 'I2C address conflict')
        addresses.add(address)
        options.extend(MODELS[key][-1])
    if config['trace'] is not None:
        options.extend(['--replay', str(inside(base, config['trace'], '.trace'))])
    return inside(base, config['source'], '.c'), options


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
            rows = [''.join('#' if byte & (128 >> bit) else ' '
                            for byte in pixels[y:y+16] for bit in range(8))
                    for y in range(0, 1024, 16)]
            lit = [i for i, row in enumerate(rows) if '#' in row]
            print('Frame', frame)
            if not lit:
                print('(blank)')
                continue
            start = min(row.index('#') for row in rows if '#' in row)
            for row in rows[lit[0]:lit[-1]+1]:
                print(row[start:].rstrip())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['list', 'check', 'run', 'debug', 'show'])
    parser.add_argument('project', nargs='?', default='weather',
                        help='weather, a device ID, or a local project JSON file')
    parser.add_argument('--catalog', type=Path, default=SDK, help='SDK data directory')
    args = parser.parse_args()
    args.catalog = args.catalog.resolve()
    entries = catalog(args.catalog)
    if args.action == 'list':
        for key, item in entries.items():
            print('%s %s  0x%02x  %s  [simulation only]' %
                  (key, item['version'], item['address'], item['name']))
        return 0
    source, options = project(args.project, entries, args)
    with tempfile.TemporaryDirectory(prefix='cvmlab-') as work:
        image = str(Path(work) / 'project.cvm')
        subprocess.run([BIN/'cvmcc', '-g', str(source), '-lperipherals', '-o', image],
                       check=True)
        cmd = [BIN/'cvm', *options]
        subprocess.run(cmd + ['--verify', image], check=True)
        if args.action == 'check':
            return 0
        if args.action == 'debug':
            return subprocess.call([BIN/'cvmdbg', '--tui', *options, image])
        frames = Path(work) / 'frames.pbm'
        if args.action == 'show':
            require('--ssd1306' in options, 'project has no display')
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

"""Check deployment versions of the actual frozen app and all native helpers."""
import re
import subprocess
import sys

MACOS = '12.0'
GLIBC = '2.35'


def check_versions(path, report, mac):
    pattern = r'minos\s+(\d+\.\d+)' if mac else r'GLIBC_(\d+\.\d+)'
    ceiling = MACOS if mac else GLIBC
    versions = re.findall(pattern, report)
    if mac and not versions:
        raise ValueError(f'Unknown macOS deployment target in {path}')
    for version in versions:
        if tuple(map(int, version.split('.'))) > tuple(map(int, ceiling.split('.'))):
            raise ValueError(f'{path} requires {version}, above package baseline {ceiling}')


def check_app(app):
    mac = sys.platform == 'darwin'
    for path in app.rglob('*'):
        if path.is_symlink() or not path.is_file():
            continue
        with path.open('rb') as stream:
            magic = stream.read(4)
        if mac and magic in (b'\xcf\xfa\xed\xfe', b'\xca\xfe\xba\xbe'):
            command = ['otool', '-arch', 'arm64', '-l', path]
        elif not mac and magic == b'\x7fELF':
            command = ['readelf', '--version-info', path]
        else:
            continue
        check_versions(path, subprocess.check_output(command, text=True), mac)

"""Validate a desktop build and stage the exact downloads for GitHub Releases."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'src'))
from studio_version import read_version

PRIMARY = {'linux-x86_64': 'linux-x86_64.AppImage',
           'macos-arm64': 'macos-arm64.dmg',
           'windows-x86_64': 'windows-x86_64-setup.exe'}
SUFFIXES = (*PRIMARY.values(), 'linux-x86_64.tar.gz', 'macos-arm64.zip', 'windows-x86_64.zip')


def digest(path):
    checksum = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            checksum.update(chunk)
    return checksum.hexdigest()


def assemble(source, output, version, commit, tag=None):
    if tag is not None and tag != 'v' + version:
        raise ValueError('Expected tag v' + version)
    if not re.fullmatch('[0-9a-f]{40}', commit):
        raise ValueError('Expected a full Git commit ID')
    names = {f'CVMStudio-{version}-{suffix}' for suffix in SUFFIXES}
    actual = {p.name for p in source.iterdir()}
    if actual != names:
        raise ValueError(f'Missing {sorted(names - actual)}, unexpected {sorted(actual - names)}')
    for path in source.iterdir():
        if path.is_symlink() or not path.is_file() or not path.stat().st_size:
            raise ValueError('Invalid package ' + path.name)

    # Require a fresh directory so a previous release cannot leak into this one.
    output.mkdir(parents=True)
    hashes = {}
    for name in sorted(names):
        shutil.copyfile(source/name, output/name)
        hashes[name] = digest(output/name)
    manifest = dict(version=version, commit=commit, prerelease='-' in version,
                    recommended={platform: f'CVMStudio-{version}-{suffix}'
                                 for platform, suffix in PRIMARY.items()},
                    packages=hashes, sizes={name: (output/name).stat().st_size for name in hashes})
    (output/'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='ascii')
    hashes['manifest.json'] = digest(output/'manifest.json')
    (output/'SHA256SUMS').write_text(''.join(f'{sha}  {name}\n' for name, sha in hashes.items()),
                                    encoding='ascii')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--commit', required=True)
    parser.add_argument('--tag')
    args = parser.parse_args()
    assemble(args.source, args.output, read_version(ROOT), args.commit, args.tag)

#!/usr/bin/env python3
"""Install a local simulator package or create an editable project from it."""
import argparse
from pathlib import Path
import re
import shutil
import sys
import tempfile

from cvmproject import SDK, VERSION, catalog, read, require, user_directory, validate_project


def identifier(value):
    """One portable directory component, never a path or option."""
    require(isinstance(value, str) and re.fullmatch('[a-z][a-z0-9-]{0,47}', value)
            and not re.fullmatch('con|prn|aux|nul|com[0-9]|lpt[0-9]', value),
            'Invalid package ID')
    return value


def inspect(folder):
    """Limit a package to the files a schema 1 simulator project can use."""
    require(folder.is_dir() and not folder.is_symlink(), 'Expected a regular package directory')
    for file in folder.iterdir():
        require(not file.is_symlink() and file.is_file() and file.stat().st_size <= 1024*1024,
                'Only regular files up to 1 MiB are supported')
    meta = read(folder/'package.json', 'schema id kind version name')
    identifier(meta['id'])
    require(meta['kind'] in ('board', 'device') and isinstance(meta['name'], str)
            and 0 < len(meta['name']) <= 100 and meta['name'].isprintable()
            and isinstance(meta['version'], str)
            and re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', meta['version']), 'Invalid package metadata')
    project = read(folder/'project.json', 'schema board source devices requires pins trace',
                   ('build', 'build_type', 'oled_address'))
    build = project.get('build', {})
    require(isinstance(build, dict) and set(build) <= {'sources', 'headers', 'libraries'},
            'Packages may only declare sources, headers and SDK libraries')
    plan = validate_project(folder, project, catalog(SDK))
    require(not plan.desktop, 'Expected a simulation target')
    names = [p.name for p in plan.sources + plan.headers]
    if project['trace'] is not None:
        names.append(project['trace'])
    require(len(names) <= 128 and all(re.fullmatch('[A-Za-z0-9_][A-Za-z0-9_.-]*', n) for n in names),
            'Use portable filenames in a single directory')
    names.extend(('project.json', 'package.json'))
    require(len(set(n.casefold() for n in names)) == len(names)
            and set(names) == {p.name for p in folder.iterdir()}, 'Unexpected or missing package file')
    for name in names:
        (folder/name).read_text(encoding='utf-8')
    return meta, names


def copy(folder, destination, install):
    """Stage a validated copy, without copying project settings or executing code."""
    meta, names = inspect(folder)
    if install:
        destination = destination/meta['id']
    else:
        require(meta['id'] == folder.name, 'Mismatched package ID')
    require(not destination.exists() and not destination.is_symlink(),
            'Destination already exists: ' + str(destination))
    destination.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        staged = Path(temp)/'copy'
        staged.mkdir()
        for name in names:
            shutil.copyfile(folder/name, staged/name)
        require(inspect(staged)[0] == meta, 'Package changed during copy')
        if not install:
            (staged/'package.json').unlink()
        staged.rename(destination)
    print(destination if install else destination/'project.json')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--version', action='version', version='CVM ' + VERSION)
    parser.add_argument('--store', type=Path)
    commands = parser.add_subparsers(dest='action', required=True)
    commands.add_parser('list')
    commands.add_parser('install').add_argument('folder', type=Path)
    new = commands.add_parser('new')
    new.add_argument('id', type=identifier)
    new.add_argument('destination', type=Path)
    args = parser.parse_args()
    if args.store is None:
        args.store = user_directory()/'packages'
    if args.action == 'install':
        copy(args.folder, args.store, True)
    elif args.action == 'new':
        copy(args.store/args.id, args.destination, False)
    else:
        for folder in sorted(args.store.glob('*')):
            meta, _ = inspect(folder)
            require(meta['id'] == folder.name, 'Mismatched package ID')
            print(meta['id'], meta['version'], meta['kind'], meta['name'])


if __name__ == '__main__':
    try:
        main()
    except (ValueError, TypeError, OSError, RecursionError) as error:
        sys.exit('cvmpack: ' + str(error))

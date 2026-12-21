"""Record reproducible build identifiers and available runtime notices."""
from importlib import metadata
import os
from pathlib import Path
import re
import sys
import sysconfig


def describe(app, sdk, version, system, arch):
    commit = os.environ.get('GITHUB_SHA', '')
    if not re.fullmatch('[0-9a-f]{40}', commit):
        commit = 'local'
    folder = sdk/'share/doc/cvm'
    (sdk/'share/cvm/build.txt').write_text(
        f'{system} {arch} · {commit[:12]}\n', encoding='utf-8')
    distribution = metadata.distribution('pyinstaller')
    import tkinter
    tcl = Path(tkinter.Tcl().eval('info library'))
    notices = [Path(sysconfig.get_path('stdlib'))/'LICENSE.txt',
               Path(sys.base_prefix)/'LICENSE.txt', tcl/'license.terms',
               tcl.parent/'tk8.6/license.terms']
    if system == 'windows':
        serial = metadata.distribution('pyserial')
        for item in serial.files or []:
            if item.name.lower().startswith(('license', 'copying')):
                notices.append(Path(serial.locate_file(item)))
    for item in distribution.files or []:
        if item.name.lower().startswith(('license', 'copying')):
            notices.append(Path(distribution.locate_file(item)))
    if system == 'linux':
        for package in ('python3.10', 'tcl8.6', 'tk8.6', 'libssl3', 'zlib1g',
                        'libbz2-1.0', 'liblzma5', 'libfreetype6', 'libfontconfig1',
                        'libx11-6', 'libxcb1', 'libpng16-16'):
            notices.append(Path('/usr/share/doc')/package/'copyright')
    with (folder/'notices.md').open('a', encoding='utf-8') as out:
        out.write(f'\n## Studio {version} · {system} {arch}\n\n')
        out.write(f'Python {sys.version.split()[0]}, Tcl {tkinter.TclVersion}, '
                  f'Tk {tkinter.TkVersion}, PyInstaller {distribution.version}\n\n')
        names = {file.name for file in app.rglob('*') if file.is_file() and
                 (file.suffix.lower() in ('.dll', '.pyd', '.dylib') or '.so' in file.name)}
        out.writelines('- ' + name + '\n' for name in sorted(names))
        emitted = set()
        for path in notices:
            if path.is_file():
                text = path.read_text(encoding='utf-8', errors='replace')
                if text not in emitted:
                    emitted.add(text)
                    out.write(f'\n## {path.parent.name} / {path.name}\n\n{text}\n')

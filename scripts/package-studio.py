"""Build and smoke-test a native offline Studio bundle from a CMake install."""
import argparse
import os
from compatibility import MACOS, check_app
from studio_metadata import describe
from pathlib import Path
import platform
import plistlib
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'src'))
from studio_version import read_version
from studio_firmware import MONITORS, monitor_image


def run(*args):
    subprocess.run(args, check=True)


def linux(app, output, runtime, name):
    (app/'AppRun').write_text('#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/CVMStudio" "$@"\n')
    (app/'AppRun').chmod(0o755)
    (app/'studio.desktop').write_text(
        '[Desktop Entry]\nType=Application\nName=CVM Studio\nExec=AppRun\n'
        'Icon=studio\nCategories=Development;IDE;\n')
    shutil.copyfile(ROOT/'themes/studio.svg', app/'studio.svg')
    shutil.make_archive(str(output/name), 'gztar', app.parent, app.name)
    image = output/(name + '.AppImage')
    run('mksquashfs', app, image, '-noappend', '-offset', str(runtime.stat().st_size),
        '-all-root', '-no-progress')
    with image.open("r+b") as stream:
        stream.write(runtime.read_bytes())
    image.chmod(0o755)
    run(image, '--appimage-extract-and-run', '--self-test')


def package(sdk, output, runtime, firmware):
    mac = sys.platform == 'darwin'
    win = sys.platform == 'win32'
    if not (sdk/'bin/cvmstudio').is_file():
        raise SystemExit('Expected a freshly installed CMake SDK')
    if not (mac or win or runtime):
        raise SystemExit('Pass --runtime with the verified x86_64 AppImage runtime')
    version = read_version(ROOT)
    images = {spec[0]: monitor_image(firmware, version, cpu) for cpu, spec in MONITORS.items()}
    notices = (firmware/'pico2-notices.txt').read_text(encoding='utf-8', errors='replace')
    if not notices.strip():
        raise SystemExit('Missing Pico 2 notices')
    if version != read_version(sdk/'share/cvm'):
        raise SystemExit('Installed headers do not match the checkout')
    for tool in ('cvm', 'cvmpp', 'cvmscan', 'cvmparse', 'cvmgen', 'cvmbasic', 'cvmld', 'cvmdbg', 'cvmagent', 'cvmmon'):
        actual = subprocess.check_output([sdk/'bin'/tool, '--version'], text=True)
        if actual.strip() != 'CVM ' + version:
            raise SystemExit('Wrong SDK version for ' + tool)
    system = 'macos' if mac else 'windows' if win else 'linux'
    machine = platform.machine().lower()
    arch = {'amd64': 'x86_64', 'aarch64': 'arm64'}.get(machine, machine)
    if system == 'linux' and arch != 'x86_64':
        raise SystemExit('The AppImage runtime requires Linux x86_64')
    name = f'CVMStudio-{version}-{system}-{arch}'
    numeric = version.split('-')[0]
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work = Path(tmp)
        flags = ['--windowed'] if mac else (['--hide-console', 'hide-early'] if win else [])
        identity = os.environ.get('CVM_MAC_IDENTITY') if mac else None
        if identity:
            flags.extend(['--codesign-identity', identity])
        if mac:
            flags.extend(['--icon', ROOT/'themes/studio.icns',
                          '--osx-bundle-identifier', 'io.github.embedded-vm.cvmstudio'])
        if win:
            flags.extend(['--icon', ROOT/'themes/studio.ico'])
        run(sys.executable, '-m', 'PyInstaller', '--noconfirm', '--onedir', *flags,
            '--name', 'CVMStudio', '--distpath', work/'dist', '--workpath', work/'work',
            '--specpath', work, 'src/cvmstudio.py')
        app = work/'dist'/('CVMStudio.app' if mac else 'CVMStudio')
        dest = app/'Contents/Resources' if mac else app
        shutil.copytree(sdk, dest/'sdk', ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
        for filename, image in images.items():
            (dest/'sdk/bin'/filename).write_bytes(image)
        with (dest/'sdk/share/doc/cvm/notices.md').open('a', encoding='utf-8') as doc:
            doc.write('\n## Pico 2 firmware\n\n' + notices + '\n')
        describe(app, dest/'sdk', version, system, arch)
        if mac:
            plist = app/'Contents/Info.plist'
            info = plistlib.loads(plist.read_bytes())
            info.update(CFBundleDisplayName='CVM Studio', CFBundleName='CVM Studio',
                        LSMinimumSystemVersion=MACOS, CFBundleVersion=numeric, CFBundleShortVersionString=numeric,
                        CVMVersion=version)
            plist.write_bytes(plistlib.dumps(info))
            if identity:
                signing = ['codesign', '--force', '--options', 'runtime', '--timestamp', '--sign', identity]
                for tool in (dest/'sdk/bin').iterdir():
                    if tool.is_file() and tool.read_bytes()[:4] == bytes.fromhex('cffaedfe'):
                        run(*signing, tool)
                run(*signing, app)
            else:
                run('codesign', '--force', '--deep', '--sign', '-', app)
            run('codesign', '--verify', '--strict', '--deep', app)
        exe = (app/'Contents/MacOS' if mac else app)/('CVMStudio.exe' if win else 'CVMStudio')
        if not win:
            check_app(app)
        run(exe, '--self-test')
        if win:
            shutil.make_archive(str(output/name), 'zip', app.parent, app.name)
            run('iscc', '/DCvmVersion=' + version, '/DNumericVersion=' + numeric,
                '/F' + name + '-setup', '/DSourceDir=' + str(app), '/O' + str(output), 'scripts/studio.iss')
        elif mac:
            run('ditto', '-c', '-k', '--keepParent', app, output/(name + '.zip'))
            image = output/(name + '.dmg')
            run('dmgbuild', '-s', 'scripts/dmg-settings.py', '-D', 'app=' + str(app),
                'CVM Studio', image)
            if identity:
                run('codesign', '--timestamp', '--sign', identity, image)
            run('hdiutil', 'verify', image)
        else:
            linux(app, output, runtime, name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk', type=Path)
    parser.add_argument('--runtime', type=Path)
    parser.add_argument('--output', type=Path, default=Path('build/packages'))
    parser.add_argument('--firmware', type=Path, default=Path('build/firmware/bin'))
    args = parser.parse_args()
    package(args.sdk.resolve(), args.output.resolve(), args.runtime, args.firmware)

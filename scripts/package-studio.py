"""Build and smoke-test a native offline Studio bundle from a CMake install."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(*args):
    subprocess.run(args, check=True)


def linux(app, output, runtime):
    (app/'AppRun').write_text('#!/bin/sh\nexec "$(dirname "$0")/CVMStudio" "$@"\n')
    (app/'AppRun').chmod(0o755)
    (app/'studio.desktop').write_text(
        '[Desktop Entry]\nType=Application\nName=CVM Studio\nExec=AppRun\n'
        'Icon=studio\nCategories=Development;IDE;\n')
    (app/'studio.svg').write_text(
        '<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128">'
        '<rect width="128" height="128" rx="24" fill="#102330"/>'
        '<path d="M50 30L16 64L50 98M78 30L112 64L78 98" stroke="#71e2c0" '
        'stroke-width="12" fill="none"/></svg>')
    shutil.make_archive(str(output/'Studio-linux'), 'gztar', app.parent, app.name)
    image = output/'Studio-x86_64.AppImage'
    run('mksquashfs', app, image, '-noappend', '-offset', str(runtime.stat().st_size),
        '-all-root', '-no-progress')
    with image.open("r+b") as stream:
        stream.write(runtime.read_bytes())
    image.chmod(0o755)
    run(image, '--appimage-extract-and-run', '--self-test')


def package(sdk, output, runtime):
    mac = sys.platform == 'darwin'
    win = sys.platform == 'win32'
    if not (sdk/'bin/cvmstudio').is_file():
        raise SystemExit('Expected a freshly installed CMake SDK')
    if not (mac or win or runtime):
        raise SystemExit('Pass --runtime with the verified x86_64 AppImage runtime')
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work = Path(tmp)
        flags = ['--windowed'] if mac else (['--hide-console', 'hide-early'] if win else [])
        run(sys.executable, '-m', 'PyInstaller', '--noconfirm', '--onedir', *flags,
            '--name', 'CVMStudio', '--distpath', work/'dist', '--workpath', work/'work',
            '--specpath', work, 'src/cvmstudio.py')
        app = work/'dist'/('CVMStudio.app' if mac else 'CVMStudio')
        dest = app/'Contents/Resources' if mac else app
        shutil.copytree(sdk, dest/'sdk', ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
        if mac:
            run('codesign', '--force', '--deep', '--sign', '-', app)
        exe = (app/'Contents/MacOS' if mac else app)/('CVMStudio.exe' if win else 'CVMStudio')
        run(exe, '--self-test')
        if win:
            shutil.make_archive(str(output/'Studio-windows'), 'zip', app.parent, app.name)
            run('iscc', '/DSourceDir=' + str(app), '/O' + str(output), 'scripts/studio.iss')
        elif mac:
            run('ditto', '-c', '-k', '--keepParent', app, output/'Studio-mac.zip')
            run('hdiutil', 'create', '-ov', '-srcfolder', app, '-format', 'UDZO',
                output/'Studio-mac.dmg')
        else:
            linux(app, output, runtime)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk', type=Path)
    parser.add_argument('--runtime', type=Path)
    parser.add_argument('--output', type=Path, default=Path('build/packages'))
    args = parser.parse_args()
    package(args.sdk.resolve(), args.output.resolve(), args.runtime)

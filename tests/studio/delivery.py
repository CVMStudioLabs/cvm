"""Run shipped downloads in a fresh profile away from the build directory."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

packages = Path(sys.argv[1]).resolve()


def package(suffix):
    item, = packages.glob('CVMStudio-*' + suffix)
    return item


def run(*command):
    subprocess.run(command, cwd=work, env=env, timeout=90, check=True)


def smoke(*command):
    run(*command, '--self-test')
    for cpu in ('arm', 'riscv'):
        name = f'cvmmon-pico2-{cpu}.uf2'
        saved = home/name
        options = [] if cpu == 'arm' else ['--pico2-cpu', cpu]
        run(*command, '--save-pico2', saved, *options)
        assert saved.read_bytes() == (packages.parent/'firmware/bin'/name).read_bytes()
        saved.unlink()
    destination = home/'My Projects'/'First example'
    run(*command, '--new', 'thermometer', destination)
    assert (destination/'project.json').is_file()
    shutil.rmtree(destination)


def mac_test(app):
    run('codesign', '--verify', '--strict', '--deep', app)
    smoke(app/'Contents/MacOS/CVMStudio')


with tempfile.TemporaryDirectory(prefix='Studio delivery ') as directory:
    work = Path(directory).resolve()
    home = work/'New User'
    home.mkdir()
    env = dict(os.environ, HOME=str(home), APPDATA=str(home), USERPROFILE=str(home),
               XDG_DATA_HOME=str(home/'data'))
    env.pop('PYTHONPATH', None)
    if sys.platform == 'darwin':
        volume = work/'Volume'
        volume.mkdir()
        dest = home/'Applications/CVMStudio.app'
        dest.parent.mkdir()
        run('hdiutil', 'attach', '-readonly', '-nobrowse', '-mountpoint', volume, package('.dmg'))
        try:
            assert (volume/'Applications').resolve() == Path('/Applications').resolve()
            run('ditto', volume/'CVMStudio.app', dest)
        finally:
            run('hdiutil', 'detach', volume)
        mac_test(dest)
        run('ditto', '-x', '-k', package('.zip'), work/'Unpacked')
        mac_test(work/'Unpacked/CVMStudio.app')
    elif sys.platform == 'win32':
        shutil.unpack_archive(package('.zip'), work)
        smoke(work/'CVMStudio/CVMStudio.exe')
    else:
        run('tar', 'xzf', package('.tar.gz'))
        app = work/'CVMStudio'
        smoke(app/'AppRun')
        smoke(package('.AppImage'), '--appimage-extract-and-run')
        sys.path.insert(0, str(app/'sdk/bin'))
        from studio_linux import integrate, location
        from unittest.mock import patch
        with patch.dict(os.environ, env, clear=True):
            run(package('.AppImage'), '--appimage-extract-and-run', '--install-user')
            entry, = (home/'data/applications').glob('*.desktop')
            assert f'Exec="{location()}/AppRun" %f' in entry.read_text()
            assert not (home/'.local/bin/cvmstudio').exists()
            smoke(location()/'AppRun')
            integrate(app, launcher=True)
            smoke(location()/'AppRun')
            integrate(app)
            smoke(home/'.local/bin/cvmstudio')
            integrate(app, remove=True)
            assert not location().exists()

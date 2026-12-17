"""One isolated Studio exercise per CTest case, using the built SDK."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
BIN = ROOT / 'bin'
sys.path.insert(0, str(BIN))
from studio_session import Session, create


def rejected(action):
    try:
        action()
    except ValueError:
        return
    raise AssertionError('expected rejection')


def check(case, root):
    folder = root / 'project with spaces'
    if case == 'examples':
        for name, output in [('led', 'LED on'), ('hello', 'Hello'), ('timer', '250 ms'),
                             ('weather', 'sensor unavailable'), ('emc2101', '23 C'),
                             ('ssd1306', ''), ('events', '')]:
            path = create(name, root / name)
            studio = Session(path)
            assert studio.execute('run') == 'Guest exit 0', studio.build
            assert output in studio.console
            if name in ('weather', 'ssd1306'):
                assert '#' in studio.display
        return
    path = create('counter', folder)
    studio = Session(path)
    main, other, header = studio.buffers
    if case == 'layers':
        from unittest.mock import patch
        from studio_session import new_project
        home = root/'home'
        with patch('pathlib.Path.home', return_value=home), patch('sys.platform', 'linux'):
            first = Session(new_project(root/'first'))
            defaults = home/'.config/cvmbench/settings.json'
            assert first.plan.desktop and defaults.is_file()
            assert first.local == root/'first/.cvmbench/settings.json'
            defaults.write_text('{"build_type":"Release","board":"sim-pico2"}')
            second = Session(new_project(root/'second'))
            assert second.plan.build_type == 'Release'
            assert second.plan.options == ['--target', 'sim-pico2']
            assert Session(first.path).plan == first.plan
            original = second.path.read_bytes()
            second.configure('Debug', 'vm')
            assert second.path.read_bytes() == original
            assert Session(second.path).plan.desktop
            assert json.loads(defaults.read_text())['board'] == 'sim-pico2'
            second.local.write_text('{}')
            rejected(lambda: second.configure('Debug', 'sim'))
            rejected(lambda: second.execute('run'))
    elif case == 'targets':
        for target in ('sim', 'sim-pico2', 'sim-f446re', 'sim-feather', 'vm'):
            studio.configure('Debug', target)
            assert Session(path).plan.options == ['--target', target]
            assert studio.execute('run') == 'Guest exit 0'
        weather = Session(create('weather', root/'weather'))
        original = weather.path.read_bytes()
        rejected(lambda: weather.configure('Debug', 'vm'))
        rejected(lambda: weather.configure('Invalid', 'sim'))
        assert weather.path.read_bytes() == original
    elif case == 'modes':
        for mode in ('Release', 'Debug'):
            studio.configure(mode, 'vm')
            assert studio.execute('build') == 'Build passed'
            image = studio.artifact
            assert image == folder/'build'/mode/'app.cvm' and image.is_file()
            assert image.with_suffix('.cvmd').exists() == (mode == 'Debug')
            if mode == 'Release':
                rejected(lambda: studio.execute('debug'))
            assert subprocess.check_output([BIN/'cvm', '--target', 'vm', image]) == b'counter ok\n'
    elif case == 'membership':
        created = folder/'work.c'
        moved = folder/'helper.c'
        studio.change_file('create', created)
        studio.change_file('rename', created, moved)
        assert not created.exists() and moved.exists()
        studio.change_file('remove', moved)
        assert moved.exists() and moved not in Session(path).plan.sources
        studio.change_file('add', moved)
        assert moved in Session(path).plan.sources
        rejected(lambda: studio.change_file('add', moved))
        rejected(lambda: studio.change_file('remove', main.path))
        rejected(lambda: studio.change_file('rename', main.path, moved))
        rejected(lambda: studio.change_file('create', root/'outside.c'))
        studio.change_file('rename', main.path, folder/'entry.c')
        assert Session(path).execute('run') == 'Guest exit 0'
    elif case == 'manifest':
        original = path.read_bytes() + b' '
        path.write_bytes(original)
        rejected(lambda: studio.configure('Release', 'vm'))
        rejected(lambda: studio.change_file('remove', other.path))
        assert path.read_bytes() == original
    elif case == 'recovery':
        assert studio.execute('run') == 'Guest exit 0'
        assert studio.console == 'counter ok\n'
        other.goto(5, 0)
        other.edit('return + ;')
        assert studio.execute('run') == 'Build failed'
        assert not studio.console and not studio.resources
        assert 'error' in studio.jump()
        assert studio.active == 1 and other.location[0] == 5
        assert studio.execute('debug', lambda _: sys.exit('stale image')) == 'Build failed'
        other.text, other.pos = other.history.pop()
        assert studio.execute('run') == 'Guest exit 0'
        assert studio.console == 'counter ok\n'
    elif case == 'external':
        main.edit('/* local */')
        header.path.write_text('/* external */')
        rejected(studio.save)
        assert main.path.read_bytes() == main.original
        assert header.path.read_text() == '/* external */'
    elif case == 'budget':
        main.text = 'int main(void) { for (;;) {} return 0; }'
        assert studio.execute('run') == 'Guest exit 125'
        assert 'budget exhausted' in studio.runtime and not studio.console
    elif case == 'paths':
        includes = folder / 'my headers'
        includes.mkdir()
        header.path.rename(includes / header.path.name)
        data = json.loads(path.read_text())
        data['build'].update(headers=['my headers/counter.h'], includes=['my headers'],
                             library_paths=['.'], flags=['-O1', '-Wall'])
        path.write_text(json.dumps(data))
        rejected(lambda: studio.execute('run'))
        assert Session(path).execute('run') == 'Guest exit 0'
        assert subprocess.check_output([sys.executable, BIN/'cvmlab', 'run', path]) == b'counter ok\n'
    elif case == 'invalid':
        data = json.loads(path.read_text())
        (folder / 'escape').symlink_to(root, target_is_directory=True)
        for key, value in [('sources', ['main.c']), ('flags', ['--standalone']),
                           ('flags', ['-oout']), ('headers', ['../counter.h']),
                           ('includes', ['escape']), ('libraries', ['../guest']),
                           ('sources', 'counter.c'), ('script', ['echo'])]:
            data['build'] = {key: value}
            path.write_text(json.dumps(data))
            rejected(lambda: Session(path))
    elif case == 'create':
        dest = root / 'new'
        cmd = [sys.executable, BIN/'cvmstudio', '--new', 'hello', dest]
        subprocess.run(cmd, check=True)
        (dest/'hello.c').write_text('keep')
        assert subprocess.run(cmd).returncode != 0
        assert (dest/'hello.c').read_text() == 'keep'
    else:
        raise ValueError(case)


with tempfile.TemporaryDirectory(dir=ROOT/'build') as temp:
    check(sys.argv[1], Path(temp))

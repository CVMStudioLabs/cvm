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
    if case == 'recovery':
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

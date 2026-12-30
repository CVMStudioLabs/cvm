"""One isolated standalone export scenario with the built SDK."""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, sys.argv[1])
from studio_export import Export
from studio_session import Session, create


def rejected(action):
    try:
        action()
    except ValueError:
        return
    raise AssertionError('unsafe export accepted')


case = sys.argv[2]
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    target = root/('My App.exe' if sys.platform == 'win32' else 'My App')
    example = {'basic': 'basic-desktop', 'board': 'blink', 'multi': 'maze'}.get(case, 'desktop')
    session = Session(create(example, root/'Source project'))
    if case == 'board':
        rejected(lambda: Export(session, target))
        rejected(lambda: session.execute('export', export=object()))
    elif case == 'protect':
        for path in (session.path, session.buffers[0].path, session.local, session.outputs()[0]):
            rejected(lambda: Export(session, path))
        if sys.platform != 'win32':
            target.symlink_to(session.path)
            rejected(lambda: Export(session, target))
    elif case in ('compile_error', 'pack_error', 'changed'):
        target.write_bytes(b'previous version')
        export = Export(session, target)
        if case == 'compile_error':
            session.buffers[0].text = 'int main( {'
        if case == 'changed':
            target.write_bytes(b'changed externally')
        previous = target.read_bytes()

        def run(cmd, **kwargs):
            if case == 'pack_error' and '--pack' in cmd:
                return subprocess.CompletedProcess(cmd, 0, b'incomplete', b'')
            return subprocess.run(cmd, **kwargs)

        assert session.execute('export', export=export, run=run) == 'Build failed', session.build
        assert target.read_bytes() == previous and session.artifact is None
    else:
        if case == 'multi':
            session.update(dict(session.data, build_type='Release'))
        assert session.execute('build') == 'Build passed', session.build
        normal = session.artifact
        files = {p: p.read_bytes() for p in normal.parent.iterdir() if p.is_file()}
        plan = session.plan
        if case == 'c':
            session.buffers[0].text = '#include <stdio.h>\nint main(void){puts("Latest");return 0;}'
        target.write_bytes(b'old')
        assert session.execute('export', export=Export(session, target)).startswith('Executable built:'), session.build
        assert session.artifact == target and session.plan == plan
        assert session.build.startswith('Release build')
        assert all(p.read_bytes() == data for p, data in files.items())
        assert session.execute('clean') == 'Clean complete'
        assert session.execute('run') == 'Guest exit 0', session.build
        moved = root/'Elsewhere'
        moved.mkdir()
        exe = target.rename(moved/target.name)
        output = subprocess.check_output([exe], cwd=moved, timeout=5)
        assert output.decode().replace('\r\n', '\n') == session.console.replace('\r\n', '\n')
        if case == 'c':
            assert output.strip() == b'Latest'

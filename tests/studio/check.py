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
    if case in ('standalone_cycle', 'standalone_scope'):
        from studio_session import local_includes
        folder.mkdir()
        source = folder/'main.c'
        header = folder/'local.h'
        other = root/'local.h'
        source.write_text('#include "local.h"')
        header.write_text('#include "../local.h"')
        other.write_text('old')
        edits = {other: 'new'}
        if case == 'standalone_cycle':
            edits[header] = '#include "main.c"\n#include "../local.h"'
            assert list(local_includes(source, source.read_text(), edits)) == [
                (header, edits[header]), (other, 'new')]
        else:
            assert dict(local_includes(source, source.read_text(), edits, folder)) == {
                header: header.read_text()}
        return
    if case in ('standalone_outputs', 'standalone_errors', 'standalone_disk'):
        from studio_session import SingleFile, Buffer
        src = root/'program.c'
        src.write_text('int main(void) { return 3; }')
        buf = Buffer(src)
        session = SingleFile(buf, root/'scratch')
        if case == 'standalone_outputs':
            assert session.execute('build') == 'Build passed'
            artifact = session.artifact
            assert artifact.exists() and not (root/'build').exists()
            assert session.execute('clean') == 'Clean complete' and not artifact.exists()
            release = SingleFile(buf, root/'scratch', 'Release')
            rejected(lambda: release.execute('debug'))
        elif case == 'standalone_errors':
            buf.text = 'int main(void) { return 2 }'
            assert session.execute('run') == 'Build failed'
            assert session.issues[0].path.samefile(src)
            buf.text = ''
            assert session.execute('build') == 'Build failed'
            assert 'undefined symbol' in session.build and '0 errors' not in session.build
            assert not session.issues  # The implicit entry point has no source token.
        else:
            src.write_text('/* external */')
            buf.text = 'int main(void) { return 4; }'
            rejected(lambda: session.execute('run'))
            assert src.read_text() == '/* external */'
        return
    if case == 'linux_install':
        from unittest.mock import patch
        from studio_linux import integrate, location
        if not sys.platform.startswith('linux'):
            return
        folder.mkdir()
        for name in ('AppRun', 'CVMStudio', 'studio.svg'):
            (folder/name).write_text('test')
        with patch('pathlib.Path.home', return_value=root/'New User'), patch.dict(
                'os.environ', XDG_DATA_HOME=str(root/'data')):
            integrate(folder)
            entry, = (root/'data/applications').glob('*.desktop')
            assert f'Exec="{location()}/AppRun" %f' in entry.read_text()
            assert not (root/'New User/.local/bin/cvmstudio').exists()
            integrate(folder, launcher=True)
            dest = location()
            link = root/'New User/.local/bin/cvmstudio'
            assert link.samefile(dest/'AppRun')
            (folder/'CVMStudio').write_text('new')
            integrate(folder)
            assert (dest/'CVMStudio').read_text() == 'new'
            (dest/'project.c').touch()
            rejected(lambda: integrate(folder, remove=True))
            (dest/'project.c').unlink()
            integrate(folder, remove=True)
            assert not dest.exists() and not link.is_symlink()
            assert not list((root/'data/applications').glob('*.desktop'))
        return
    if case == 'installation':
        from unittest.mock import patch
        import studio_health
        assert not studio_health.problems(True, folder)
        assert not folder.exists()
        with patch('cvmproject.BIN', folder):
            assert 'Missing or disabled tool cvmdbg' in studio_health.problems()
        with patch('studio_health.writable', return_value=False):
            assert 'Projects folder is not writable' in studio_health.problems(True, folder)
        return
    if case == 'esp32p4':
        for key in ('esp32p4', 'basic-esp32p4'):
            app = Session(create(key, root/key))
            assert app.plan.options == ['--target', 'sim-esp32p4']
            assert app.execute('run') == 'Guest exit 0', app.build
            assert app.console == 'LED on\nreleased\n25\n', app.console
            for pin in (0, 1):
                rejected(lambda: app.update(dict(app.data, pins=[pin])))
            rejected(lambda: app.configure('Debug', 'sim-esp32p4', usb=True))
            assert not Session(app.path).plan.usb
        return
    if case == 'pico_share':
        import shutil
        app = Session(create('hello', folder))
        template = Session(create('thermometer', root/'thermo'))
        app.buffers[0].text = template.buffers[0].text
        app.save()
        app.update(dict(template.data, source='hello.c', build_type='Release',
                        execution=dict(output='private/test'), trace=None))
        preview = app.shared_data()
        assert 'execution' not in preview and 'build_type' not in preview
        rejected(lambda: app.share(dict(preview, pins=[6])))
        app.share(preview)
        assert Session(app.path).plan == app.plan
        clone = root/'clone'
        shutil.copytree(folder, clone, ignore=shutil.ignore_patterns('.cvmstudio'))
        other = Session(clone/app.path.name)
        assert other.plan.build_type == 'Debug'
        assert other.execute('run') == 'Guest exit 0', other.build
        assert other.pixels and '23 C' in other.console
        app.path.write_text('{}')
        rejected(lambda: app.share(preview))
        return
    if case == 'pico_led':
        from unittest.mock import patch
        from studio_session import new_project
        with patch('studio_session.defaults', return_value={'build': {'flags': ['-Wall']}}):
            app = Session(new_project(folder, 'sim-pico2'))
        try:
            app.update(dict(app.data, pins=[25]))
        except ValueError as error:
            assert 'GP25' in str(error) and 'LED' in str(error)
        else:
            raise AssertionError('GP25 conflict missed')
        app.buffers[0].text = (ROOT/'examples/simulation/led.c').read_text()
        assert app.execute('run') == 'Guest exit 0', app.build
        assert 'LED on' in app.console
        app.buffers[0].text = app.buffers[0].text.replace('gpio_toggle', 'gpio_get')
        assert app.execute('run') == 'Guest exit 0', app.build
        assert 'LED off' in app.console
        return
    if case == 'converter_module':
        import re
        from studio_session import import_project
        starter = ROOT/'examples/desktop/converter'
        sources = [(name, (starter/name).read_bytes()) for name in ('main.c', 'convert.c', 'convert.h')]
        app = Session(import_project(folder, sources))
        assert app.execute('run') == 'Guest exit 0'
        original = app.console
        app.create_files({'display.h': 'int rounded_minutes(int value);\n',
                          'display.c': '#include "display.h"\n'})
        main = app.buffers[0]
        main.text = '#include "display.h"\n' + main.text.replace('duration = 7;', 'duration = rounded_minutes(420);')
        assert app.execute('build') == 'Build failed'
        assert 'rounded_minutes' in app.issues[0].message
        text = (ROOT/'docs/studio.md').read_text(encoding='utf-8')
        example = re.search(r'```c\n([^`]*int rounded_minutes\(int value\)[^`]*)```', text)[1]
        module = next(buf for buf in app.buffers if buf.path.name == 'display.c')
        module.text += example
        assert app.execute('run') == 'Guest exit 0' and app.console == original
        module.text = module.text.replace('/ 60;', '/ 60')
        assert app.execute('build') == 'Build failed' and app.issues[0].path == module.path
        return
    if case in ('duplicate_main', 'missing_module'):
        from studio_session import import_project
        source = b'int main(void) { return 0; }'
        units = [('main.c', source), ('second.c', source)] if case == 'duplicate_main' else [
            ('main.c', b'int missing(void);\nint main(void) { return missing(); }')]
        app = Session(import_project(folder, units))
        assert app.execute('build') == 'Build failed'
        assert {item.path.name for item in app.issues} == {name for name, _ in units}, app.build
        from studio_session import diagnostics
        windows_log = app.build.replace('\r\n', '\n').replace('\n', '\r\n')
        assert list(diagnostics(windows_log)) == app.issues
        if case == 'duplicate_main':
            assert [(i.path.name, i.row, i.col) for i in app.issues] == [
                ('second.c', 1, 5), ('main.c', 1, 5)]
            assert app.issues[1].message.startswith('note: previous definition')
        else:
            assert [(i.row, i.col) for i in app.issues] == [(2, 25)]
            assert 'undefined symbol: missing' in app.issues[0].message
        return
    if case == 'import_sources':
        from studio_session import import_project
        folder = root/'new folder'
        units = [('main.c', b'#include "value.h"\nint main(void) { return value(); }'),
                 ('value.h', b'int value(void);'), ('value.c', b'int value(void) { return 23; }')]
        for bad in (units[1:2], units + units, [('../bad.c', b'')]):
            rejected(lambda: import_project(folder, bad))
            assert not folder.exists()
        project = import_project(folder, units)
        assert Session(project).execute('run') == 'Guest exit 23'
        rejected(lambda: import_project(folder, units))
        return
    if case == 'examples':
        for name, output in [('blink', 'LED on\nLED off'), ('led', 'LED on'), ('hello', 'Hello from the CVM simulator!'), ('timer', '250 ms'),
                             ('weather', 'sensor unavailable'), ('emc2101', '23 C'),
                             ('ssd1306', ''), ('events', '')]:
            path = create(name, root / name)
            studio = Session(path)
            studio.buffers[0].text = '#include <hal/board.h>\n' + studio.buffers[0].text
            assert studio.execute('run') == 'Guest exit 0', studio.build
            assert output in studio.console
            if name in ('weather', 'ssd1306'):
                assert '#' in studio.display
        return
    path = create('counter', folder)
    studio = Session(path)
    main, other, header = studio.buffers
    if case == 'denied_save':
        from unittest.mock import patch
        original = main.path.read_bytes()
        before = set(folder.iterdir())
        main.text += '/* unsaved */'
        with patch('studio_session.os.replace', side_effect=PermissionError('read only')):
            try:
                studio.save()
            except PermissionError:
                pass
            else:
                raise AssertionError('failed save reported success')
        assert main.dirty and main.path.read_bytes() == original
        assert set(folder.iterdir()) == before
        studio.save()
        assert not main.dirty
        return
    if case == 'unicode_io':
        import queue
        from unittest.mock import Mock
        from studio_job import Job
        source = folder/'température °C.h'
        studio.change_file('create', source)
        assert source in Session(path).plan.headers
        stream = Mock()
        stream.read1.side_effect = [b'23 \xc2', b'\xb0C', b'']
        messages = queue.Queue()
        Job(studio, 'debug', messages, b'').guest_output(stream)
        assert ''.join(messages.get_nowait()[1] for _ in range(2)) == '23 °C'
        return
    if case == 'publication':
        from unittest.mock import patch
        import studio_session
        assert studio.execute('build') == 'Build passed'
        image = studio.artifact
        original = image.read_bytes()
        main.text = 'bad syntax'
        assert studio.execute('rebuild') == 'Build failed'
        assert image.read_bytes() == original
        main.text = 'int main(void) { return 9; }'
        save = studio_session.save_json
        for failure in (1, 2):
            calls = []

            def interrupt(path, data):
                calls.append(path)
                if len(calls) == failure:
                    raise OSError('disk full')
                save(path, data)

            with patch('studio_session.save_json', interrupt):
                try:
                    studio.execute('build')
                except OSError as error:
                    assert str(error) == 'disk full'
                else:
                    raise AssertionError('write failure ignored')
            if failure == 1:
                assert image.read_bytes() == original
        assert studio.execute('build') == 'Build passed'
        assert image.read_bytes() != original
        assert studio.execute('clean') == 'Clean complete'
        return
    if case == 'cleanup':
        assert studio.execute('build') == 'Build passed'
        image = studio.artifact
        symbols = image.with_suffix('.cvmd')
        assert symbols.exists()
        image.write_bytes(b'local changes')
        rejected(lambda: studio.execute('clean'))
        rejected(lambda: studio.execute('build'))
        assert image.read_bytes() == b'local changes' and symbols.exists()
        return
    if case == 'limits':
        for limits in [{'frames': 0}, {'registers': True}, {'budget': -1},
                       {'output': '../outside/app'}, {'output': '/app'}, {'ram': '64'}]:
            rejected(lambda: studio.update(dict(studio.data, execution=limits)))
        studio.update(dict(studio.data, execution={'budget': 1, 'frames': 40}))
        assert studio.execute('run') == 'Guest exit 125'
        assert studio.resources['frame_limit'] == '40' and 'budget exhausted' in studio.runtime
        return
    if case == 'macros':
        main.text = 'int main(void) { return VALUE; }\n'
        for macro in ['-o', 'OK=1\n#define X', 'VAR=1 -I/tmp']:
            rejected(lambda: studio.update(dict(studio.data, build={'defines': [macro]})))
        studio.update(dict(studio.data, build=dict(studio.data['build'], defines=['VALUE=7'])))
        assert studio.execute('run') == 'Guest exit 7', studio.build
        return
    if case == 'arguments':
        desktop = Session(create('desktop', root/'args'))
        desktop.buffers[0].text = (ROOT/'examples/desktop/arguments.c').read_text()
        value = 'quotes " and spaces'
        assert desktop.execute('run', arguments="'" + value + "'") == 'Guest exit 0', desktop.build
        assert desktop.console.strip() == value
        rejected(lambda: desktop.execute('run', arguments="'"))
        return
    if case == 'manuals':
        import re
        for doc in ['install', 'studio', 'studio-development', 'debugger', 'packaging', 'simulation']:
            page = ROOT/'docs'/(doc + '.md')
            for link in re.findall(r'\]\(([^) ]+)\)', page.read_text(encoding='utf-8')):
                name = link.split('#')[0]
                if name and '://' not in name:
                    assert (page.parent/name).exists(), (doc, link)
                if (doc.startswith('studio') or doc == 'install') and '#' in link and '://' not in link:
                    target = page.parent/name if name else page
                    titles = re.findall(r'^#{1,4} (.+)$', target.read_text(encoding='utf-8'), re.M)
                    anchors = {re.sub(r'[^\w -]', '', t.lower()).replace(' ', '-') for t in titles}
                    assert link.split('#', 1)[1] in anchors, link
        return
    if case == 'tutorial':
        import re
        text = (ROOT/'docs/studio.md').read_text(encoding='utf-8')
        greeting, program = re.findall(r'```c\n(.*?)```', text, re.S)[:2]
        from studio_session import SingleFile, Buffer
        source = root/'untitled.c'
        source.touch()
        buf = Buffer(source)
        buf.untitled = True
        buf.text = greeting
        trial = SingleFile(buf, root)
        assert trial.execute('run') == 'Guest exit 42' and buf.dirty
        assert trial.console.strip() == 'Hello from the Desktop VM!'
        example = Session(create('desktop', root/'minutes'))
        example.buffers[0].text = program
        assert example.execute('run') == 'Guest exit 0', example.build
        assert example.console.strip() == '7 minutes = 420 seconds'
        example.buffers[0].text = program.replace('duration = 7;', 'duration = 7')
        assert example.execute('build') == 'Build failed' and example.issues
        example.buffers[0].text = program.replace('duration = 7;', 'duration = 12;')
        assert example.execute('run') == 'Guest exit 0', example.build
        assert example.console.strip() == '12 minutes = 720 seconds'
        return
    if case == 'layers':
        from unittest.mock import patch
        from studio_session import new_project
        home = root/'home'
        with patch('pathlib.Path.home', return_value=home), patch('sys.platform', 'linux'):
            first = Session(new_project(root/'first'))
            defaults = home/'.config/cvmstudio/settings.json'
            assert first.plan.desktop and defaults.is_file()
            assert first.local == root/'first/.cvmstudio/settings.json'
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
        for target in ('sim', 'sim-pico2', 'sim-f446re', 'sim-feather', 'sim-esp32p4', 'vm'):
            studio.configure('Debug', target)
            assert Session(path).plan.options == ['--target', target]
            assert studio.execute('run') == 'Guest exit 0'
        thermometer = Session(create('thermometer', root/'thermometer'))
        for field in ({'pins': [4]}, {'pins': [5]}, {'oled_address': 0x48},
                      {'oled_address': True}, {'oled_address': '0x3d'}):
            rejected(lambda: thermometer.update(dict(thermometer.data, **field)))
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
        reference = root/'reference.c'
        reference.write_text('invalid standalone source')
        before = path.read_bytes()
        extra = studio.open_file(reference)
        assert studio.open_file(reference) is extra and extra not in studio.buffers
        studio.close_file(main)
        assert main in studio.buffers and main not in studio.documents
        assert studio.execute('run') == 'Guest exit 0'
        assert studio.open_file(main.path) is main and path.read_bytes() == before
        extra.text = 'changed'
        rejected(lambda: studio.close_file(extra))
        extra.text = extra.saved
        studio.close_file(extra)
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

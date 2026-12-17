"""Exercise the installed desktop using the real native SDK and disposable copies."""
from pathlib import Path
import runpy
import sys
import tempfile
import time
import tkinter as tk

BIN = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(BIN))
Desktop = runpy.run_path(str(BIN/'cvmdesk'))['Desktop']
from studio_session import Session, create


def wait(condition):
    deadline = time.monotonic() + 15
    while not condition():
        root.update()
        time.sleep(0.01)
        if time.monotonic() > deadline:
            raise AssertionError((app.status.get(), app.views['Debugger'].get('1.0', 'end'),
                                  app.views['Build'].get('1.0', 'end')))
    root.update()


def run(action):
    app.start(action)
    wait(lambda: not app.job)


def command(text):
    app.send(text)
    wait(lambda: app.ready)


with tempfile.TemporaryDirectory(prefix='Studio smoke ') as folder:
    base = Path(folder)
    path = create('weather', base/'weather')
    for name in ('counter', 'led', 'events', 'timer', 'hello', 'ssd1306', 'emc2101'):
        session = Session(create(name, base/name))
        assert session.execute('run') == 'Guest exit 0', (name, session.build, session.runtime)
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    app = Desktop(root)
    app.load(path)
    root.update()
    run('run')
    assert 'sensor unavailable' in app.views['Console'].get('1.0', 'end'), app.session.build
    assert len(app.session.pixels) == 1024
    app.editors[0].points.add(35)
    app.start('debug')
    wait(lambda: app.ready and not app.pending)
    command('c')
    assert app.editors[0].text.index('insert') == '35.0'
    assert any('sample' in line for line in app.locals)
    command('set sample = 1')
    assert 'sample = 1' in app.locals
    command('set sample = 0')
    app.temp.set('31')
    app.temperature()
    wait(lambda: app.ready)
    assert app.temp.get() == '31'
    command('delete #1')
    command('c')
    app.send('q')
    wait(lambda: not app.job)
    assert '31 C' in app.views['Console'].get('1.0', 'end')
    app.load(base/'counter/project.json')
    root.update()
    editor = app.editors[1]
    editor.text.insert('6.0', 'return + ;')
    root.update()
    run('run')
    assert app.tabs.index('current') == 1 and app.session.issues
    assert not app.session.resources and not app.session.console
    editor.text.edit_undo()
    root.update()
    run('run')
    assert 'counter ok' in app.session.console
    app.start('debug')
    wait(lambda: app.ready)
    app.stop()
    wait(lambda: not app.job)
    assert app.status.get() == 'Stopped'
    app.load(base/'events/project.json')
    app.start('debug')
    wait(lambda: app.ready)
    app.event.invoke()
    wait(lambda: app.ready)
    assert '1 events' in app.clock.get()
    command('c')
    app.send('q')
    wait(lambda: not app.job)
    assert app.views['Console'].get('1.0', 'end-1c') == 'A'
    app.load(base/'led/project.json')
    app.start('debug')
    wait(lambda: app.ready)
    command('c')
    assert app.led.cget('text').endswith('on')
    app.stop()
    wait(lambda: not app.job)
    root.destroy()

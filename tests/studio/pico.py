"""Build, debug and transfer a Pico 2 thermometer using a clean Studio profile."""
import os
from pathlib import Path
import shutil
import sys
import tempfile
import time
import tkinter as tk
from tkinter import messagebox, ttk
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
from studio_desktop import Desktop
from studio_settings import Wizard, Settings, PICO_STARTERS
from studio_session import Session


def wait(done):
    deadline = time.monotonic() + 12
    while not done():
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline, app.status.get()
    root.update()


def new(name, template):
    wizard = Wizard(app)
    wizard.location.set(str(base))
    wizard.name.set(name)
    wizard.target.set('Pico 2 (Simulator)')
    wizard.template.set(template)
    wizard.choose()
    root.update()
    assert app.session.plan.options[:2] == ['--target', 'sim-pico2']
    assert app.session.path == base/name/'project.json'


def button(name):
    app.buttons[name].invoke()
    wait(lambda: not app.job or app.ready and not app.pending)


def disconnect():
    table = app.instruments.table
    app.show_output(table)
    row = next(i for i in table.get_children() if 'TMP102' in table.item(i, 'text')
               and 'Connected' in table.item(i, 'text'))
    table.focus(row)
    # Native CI runners may not give the test application keyboard focus.
    event = tk.Event()
    event.type = tk.EventType.KeyPress
    app.instruments.adjust(event)
    wait(lambda: app.ready)
    assert app.instruments.rows[-1] == '1000 0x48 online 0', app.instruments.rows


def press(widget, label):
    for child in widget.winfo_children():
        if isinstance(child, ttk.Button) and child.cget('text') == label:
            child.invoke()
            return True
        if press(child, label):
            return True
    return False


with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, HOME=tmp, APPDATA=tmp, USERPROFILE=tmp):
    base = Path(tmp).resolve()
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    def unexpected_dialog(title, text, **kwargs):
        raise AssertionError((title, text))

    messagebox.showerror = unexpected_dialog
    app = Desktop(root)
    root.update()
    for template in ('Blink LED', 'Multi-file application'):
        wizard = Wizard(app)
        wizard.location.set(str(base))
        wizard.name.set('USB ' + template)
        assert 'Pico 2 (Hardware)' in wizard.fields['Target'].cget('values')
        wizard.target.set('Pico 2 (Hardware)')
        assert set(PICO_STARTERS) <= set(wizard.fields['Template'].cget('values'))
        wizard.template.set(template)
        wizard.choose()
        root.update()
        assert app.session.plan.usb and 'usb' not in app.session.shared_data()
        button('Build')
        assert app.status.get() == 'Build passed'
    new('Board modules', 'Multi-file application')
    button('Run')
    assert 'counter ok' in app.session.console, app.session.build
    new('Blank', 'Empty project')
    assert app.session.buffers[0].text == ''
    with patch('studio_settings.filedialog.askopenfilenames',
               return_value=list(map(str, (base/'Board modules').glob('*.[ch]')))):
        new('Imported', 'Import existing files')
    button('Run')
    assert 'counter ok' in app.session.console, app.session.build
    for label in PICO_STARTERS:
        new(label, label)
        assert app.session.plan.flags.count('--gc-sections') == 1
        button('Run')
        assert app.status.get().endswith('exit code 0'), app.session.build

    for target in ('Pico 2 (Simulator)', 'Pico 2 (Hardware)'):
        for label, stem in [('OLED graphics', 'graphics'), ('OLED numeric readout', 'readout'),
                            ('Blank graphics application', 'canvas')]:
            wizard = Wizard(app)
            wizard.location.set(str(base))
            wizard.name.set('BASIC ' + stem + (' USB' if 'Hardware' in target else ''))
            wizard.language.set('BASIC')
            wizard.target.set(target)
            assert label in wizard.fields['Template'].cget('values')
            wizard.template.set(label)
            wizard.mode.set('Release')
            assert stem + '.bas' in wizard.preview['text']
            wizard.choose()
            root.update()
            assert app.session.plan.usb == ('Hardware' in target)
            assert app.session.plan.build_type == 'Release'
            if app.session.plan.usb:
                button('Build')
                assert app.status.get() == 'Build passed', app.session.build
            else:
                button('Run')
                assert app.status.get().endswith('exit code 0'), app.session.build
                assert any(app.session.pixels) == (stem != 'canvas')
    app.history['project_language'] = 'C'

    # Follow the documented replay with its original disconnect and recovery.
    app.load(base/'Digital thermometer/project.json')
    editor = app.editors[0]
    source = editor.buf.text
    line = next(i for i, text in enumerate(source.splitlines(), 1) if 'status = tmp102_sample' in text)
    editor.text.mark_set('insert', '%d.0' % line)
    app.breakpoints()
    button('Debug')
    button('Continue')
    app.temp.set('31.25')
    app.apply.invoke()
    wait(lambda: app.ready)
    button('Next')
    button('Continue')
    disconnect()
    button('Next')
    assert any('status = ' in local and 'status = 0' not in local for local in app.locals), app.locals
    editor.text.mark_set('insert', '%d.0' % line)
    app.breakpoints()
    wait(lambda: app.ready)
    button('Continue')
    app.stop()
    wait(lambda: not app.job)
    combined = app.session.path.parent/'experiment.trace'
    with patch('studio_sim.filedialog.asksaveasfilename', return_value=str(combined)):
        assert app.instruments.save(True)
    settings = Settings(app)
    settings.trace.set(combined.name)
    settings.apply()
    root.update()
    button('Run')
    assert app.session.console.splitlines() == [
        '31.25 C', 'sensor unavailable', 'sensor unavailable', '12.5 C', '27 C']

    new('Workshop', 'Single-file application')
    editor = app.editors[0]
    editor.text.replace('1.0', 'end', source)
    root.update()
    settings = Settings(app)
    settings.detect_devices()
    settings.apply()
    root.update()
    button('Run')
    assert app.session.console.count('23 C') == 5, app.session.build
    editor.text.mark_set('insert', '%d.0' % line)
    app.breakpoints()
    button('Debug')
    button('Continue')
    assert editor.text.index('insert') == '%d.0' % line
    app.temp.set('31.25')
    app.apply.invoke()
    wait(lambda: app.ready)
    button('Next')
    assert any('value = 500' in local for local in app.locals), app.locals
    button('Continue')
    disconnect()
    editor.text.mark_set('insert', '%d.0' % line)
    app.breakpoints()
    wait(lambda: app.ready)
    assert not editor.points
    button('Continue')
    assert not app.can_inject()
    app.stop()
    wait(lambda: not app.job)
    trace = app.session.path.parent/'experiment.trace'
    with patch('studio_sim.filedialog.asksaveasfilename', return_value=str(trace)):
        assert app.instruments.save()
    settings = Settings(app)
    settings.trace.set(trace.name)
    settings.apply()
    root.update()
    app.menus['Project'].invoke('Save shared project configuration…')
    root.update()
    assert press(root, 'Save shared configuration')
    clone = base/'Shared'
    shutil.copytree(app.session.path.parent, clone, ignore=shutil.ignore_patterns('.cvmstudio', 'build'))
    other = Session(clone/'project.json')
    assert other.execute('run') == 'Guest exit 0', other.build
    assert other.console.startswith('31.25 C') and other.console.count('sensor unavailable') == 4
    assert any(other.pixels)
    root.destroy()

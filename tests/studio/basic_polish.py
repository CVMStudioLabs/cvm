"""Exercise the BASIC workflows through the Tk controls in a clean home."""
import os
from pathlib import Path
import sys
import tempfile
import time
import tkinter as tk
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
home = tempfile.TemporaryDirectory()
os.environ.update(HOME=home.name, XDG_CONFIG_HOME=home.name)
from studio_desktop import Desktop
from studio_settings import Wizard, Settings

root = tk.Tk()
app = Desktop(root)
root.update()


def check_tutorials():
    from tkinter import ttk
    choices = {w['text']: w for w in app.welcome.history.winfo_children() if isinstance(w, ttk.Button)}
    for label, target, template in [('Create a desktop project…', 'Desktop VM', 'Multi-file application'),
                                    ('Simulate a Pico 2…', 'Pico 2 (Simulator)', 'Blink LED')]:
        choices[label].invoke()
        root.update()
        form = root.grab_current()
        assert isinstance(form, Wizard)
        assert (form.target.get(), form.template.get(), form.mode.get()) == (target, template, 'Debug')
        if template == 'Blink LED':
            form.language.set('BASIC')
            form.target.set('Desktop VM')
            assert form.template.get() == 'Single-file application'
            form.target.set(target)
            assert form.template.get() == 'Blink LED'
        form.destroy()
    with patch('studio_monitor.connect') as connect:
        choices['Connect a physical Pico 2…'].invoke()
        connect.assert_called_once_with(app)
    bar = root.nametowidget(root['menu'])
    help_menu = root.nametowidget(bar.entrycget('Help', 'menu'))
    for label, topic, section in (
            ('C · Pico 2 thermometer', 'studio', 'build-a-pico-2-thermometer'),
            ('BASIC · Pico 2 Blink', 'basic', 'first-embedded-program')):
        with patch('studio_help.manual') as manual:
            choices[label].invoke()
            manual.assert_called_once_with(app, topic, section)
            manual.reset_mock()
            help_menu.invoke(label)
            manual.assert_called_once_with(app, topic, section)
    start = app.welcome.history.master.winfo_children()[0]
    button = next(b for b in start.winfo_children() if isinstance(b, ttk.Menubutton))
    assert button.winfo_viewable() and button['text'] == 'Tutorials'
    for path in (button['menu'], help_menu.entrycget('Tutorials', 'menu')):
        menu = root.nametowidget(str(path))
        assert menu.index('end') == 4
        for i, title in enumerate(('Run a desktop C greeting', 'Debug a desktop function',
                                   'First embedded program', 'Blink on a physical Pico 2',
                                   'Try it in Studio')):
            menu.invoke(i)
            root.update()
            win = next(w for w in root.winfo_children() if isinstance(w, tk.Toplevel)
                       and w.title().endswith('Offline manuals'))
            text = next(t for t in win.winfo_children() if isinstance(t, tk.Text))
            assert text.get('insert', 'insert lineend') == title, title
            assert text.bbox('insert'), title
            win.destroy()
    assert app.welcome.winfo_viewable()


check_tutorials()


def wait(predicate):
    deadline = time.monotonic() + 10
    while not predicate():
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline, app.status.get()
    root.update()


def project(name, target='Desktop VM', template='Single-file application'):
    wizard = Wizard(app)
    wizard.name.set(name)
    wizard.language.set('BASIC')
    wizard.target.set(target)
    wizard.template.set(template)
    wizard.choose()
    root.update()


def edit(source):
    app.editors[0].text.replace('1.0', 'end-1c', source)
    root.update()


def run(expected):
    app.start('run')
    wait(lambda: not app.job)
    assert app.session.console.strip() == expected, (app.session.build, app.session.runtime)


for target, source, expected in [('Desktop VM', 'PRINT SQRT(9)', '3'),
                                 ('Pico 2 (Simulator)', 'PRINT 42', '42')]:
    if target == 'Desktop VM':
        import subprocess
        if subprocess.check_output([Path(sys.argv[1])/'cvm', '--float-support']).strip() != b'enabled':
            source, expected = 'PRINT 3', '3'
    project(target, target)
    edit(source)
    run(expected)
    settings = Settings(app)
    original = app.session.plan.libraries
    assert settings.entries('libraries') == original
    settings.add_fixed()
    settings.apply()
    assert app.session.plan.libraries == original
    run(expected)
    app.close_project()

# A halted debugger can restart until a project change is requested.
project('MyProject')
wizard = Wizard(app)
assert wizard.name.get() == 'MyProject2'
assert wizard.create_button.instate(['!disabled'])
original_location = wizard.location.get()
for invalid in ('', '.', '..', '../escape', 'two/parts', 'MyProject'):
    wizard.name.set(invalid)
    assert wizard.create_button.instate(['disabled']) and wizard.validation['text']
assert 'already exists' in wizard.validation['text']
wizard.name.set('CustomProject')
wizard.location.set('relative')
assert wizard.create_button.instate(['disabled'])
wizard.location.set('~/Nested/Projects')
assert str(Path.home()/'Nested'/'Projects'/'CustomProject') in wizard.destination['text']
wizard.location.set(str(Path(home.name)/'Nested'/'Projects'))
folder = Path(home.name)/'Nested'/'Projects'/'CustomProject'
assert wizard.check_destination() == folder and str(folder) in wizard.destination['text']
assert not folder.parent.exists() and not wizard.validation['text']
folder.parent.mkdir(parents=True)
folder.touch()
wizard.create_button.invoke()
assert wizard.winfo_exists() and wizard.create_button.instate(['disabled'])
wizard.location.set(str(folder))
assert 'directory' in wizard.validation['text']
wizard.location.set(original_location)
wizard.name.set('MyProject2')
assert wizard.create_button.instate(['!disabled'])
wizard.template.set('Multi-file application')
assert 'MyProject2/   project.json, main.bas, twice.bas' in wizard.preview['text']
assert not wizard.fields['Example'].winfo_manager()
wizard.template.set('Copy an example')
assert wizard.fields['Example'].winfo_manager() == 'grid'
assert 'from the example' in wizard.preview['text']
wizard.template.set('Single-file application')
wizard.mode.set('Release')
assert 'Release' in wizard.preview['text']
wizard.mode.set('Debug')
with patch('studio_settings.messagebox.showinfo') as info:
    wizard.help_button.invoke()
    assert 'Desktop VM' in info.call_args.args[1] and info.call_args.kwargs['parent'] is wizard
    wizard.target.set('Pico 2 (Simulator)')
    wizard.template.set('Blink LED')
    assert 'blink.bas' in wizard.preview['text']
    assert wizard.language_heading['text'] == 'BASIC  ·  Blink LED  ·  blink.bas'
    wizard.language.set('C')
    assert wizard.language_heading['text'] == 'C  ·  Blink LED  ·  blink.c'
    assert 'blink.bas' not in wizard.preview['text']
    wizard.template.set('OLED display')
    wizard.language.set('BASIC')
    assert wizard.template.get() == 'Blink LED'
    wizard.target.set('Desktop VM')
    assert wizard.template.get() == 'Single-file application'
    wizard.template.set('Multi-file application')
    wizard.target.set('Pico 2 (Simulator)')
    assert 'blink.bas' in wizard.preview['text']
    wizard.language.set('C')
    assert wizard.template.get() == 'OLED display'
    wizard.language.set('BASIC')
    assert wizard.template.get() == 'Blink LED'
    wizard.focus_force()
    root.update()
    wizard.event_generate('<F1>')
    assert 'No board is needed' in info.call_args.args[1] and 'blink.bas' in info.call_args.args[1]
    assert wizard.name.get() == 'MyProject2' and root.grab_current() == wizard
    wizard.target.set('Pico 2 (Hardware)')
    wizard.help_button.invoke()
    assert 'USB data cable' in info.call_args.args[1]
assert wizard.language.get() == 'BASIC'
wizard.language.set('C')
wizard.name.set('MyChoice')
wizard.location.set(home.name)
assert wizard.name.get() == 'MyChoice'
assert 'MyChoice/' in wizard.preview['text'] and 'blink.c' in wizard.preview['text']
wizard.destroy()
from studio_workspace import Preferences, read_state, user_directory
assert app.history['project_language'] == 'BASIC'
assert read_state(user_directory()/'windows.json')['project_language'] == 'BASIC'
for preference, expected in [('C', 'C'), ('BASIC', 'BASIC'), ('Last used', 'BASIC')]:
    preferences = Preferences(app)
    preferences.values['project_language'].set(preference)
    preferences.save()
    wizard = Wizard(app)
    assert wizard.language.get() == expected
    assert wizard.target.get() != 'Pico 2 (Hardware)'
    wizard.destroy()
app.start('debug')
wait(lambda: app.ready)
hint = app.inspector.entry_hint
assert hint.winfo_viewable() and not root.grab_current()
assert hint.master is app.workbench and hint.winfo_width() > app.logs.winfo_width()
assert 'Continue (F5)' in hint.message['text'] and 'Step over (F10)' in hint.message['text']
hint.dismiss.invoke()
hint.show_once()
assert not hint.winfo_manager()
bar = root.nametowidget(root['menu'])
help_menu = root.nametowidget(bar.entrycget('Help', 'menu'))
help_menu.invoke('Restore debug entry hint')
hint.show_once()
hint.disable.invoke()
from studio_workspace import remember
remember(app)
assert read_state(user_directory()/'windows.json')['hide_debug_hint']
hint.shown = False
hint.show_once()
assert not hint.winfo_manager()
help_menu.invoke('Restore debug entry hint')
remember(app)
assert not read_state(user_directory()/'windows.json')['hide_debug_hint']
menu = app.menus['Project']
for key, label in [('Next', 'Step over'), ('Step', 'Step into')]:
    assert app.buttons[key].cget('text') == label
    assert app.menus['Debug'].entrycget(label, 'accelerator') == app.prefs['keys'][key]
app.logs.select(app.views['Console'])
assert menu.entrycget('New project…', 'state') == 'disabled'
app.send('continue')
wait(lambda: app.ready and app.completed_debug)
assert 'Output in Console' in app.status.get()
assert app.logs.select() == str(app.views['Console'])
for item in ('New project…', 'Open project…', 'Close project', 'Open recent project'):
    assert menu.entrycget(item, 'state') == 'normal', item
for action in ('Next', 'Step', 'Continue'):
    assert app.buttons[action].instate(['disabled'])
for item in ('Continue', 'Step over', 'Step into', 'Step out', 'Step instruction', 'Run to cursor'):
    assert app.menus['Debug'].entrycget(item, 'state') == 'disabled'
debug_menu = app.menus['Debug']
for name in ('Build', 'Debug'):
    assert app.menus[name].entrycget('Edit', 'accelerator') == app.prefs['keys']['Stop']
    assert app.menus[name].entrycget('Edit', 'state') == 'normal'
assert debug_menu.entrycget('Restart', 'accelerator') == app.prefs['keys']['Debug']
assert not debug_menu.entrycget('Start debugging', 'accelerator')
assert app.buttons['Stop'].cget('text') == 'Edit'
assert app.buttons['Debug'].cget('text') == 'Restart'
output = app.views['Console']
previous = output.get('1.0', 'end-1c')
assert previous.strip()
app.log('Stderr', 'old error')
app.buttons['Debug'].invoke()
wait(lambda: app.ready and app.paused)
assert debug_menu.entrycget('Restart', 'accelerator') == 'Ctrl+Shift+F5'
assert debug_menu.entrycget('Stop', 'state') == 'normal'
assert not output.get('1.0', 'end-1c')
assert not app.views['Stderr'].get('1.0', 'end-1c')
assert '> restart' in app.views['Debugger'].get('1.0', 'end')
assert app.logs.select() == str(output)
assert app.buttons['Continue'].instate(['!disabled'])
app.send('continue')
wait(lambda: app.ready and app.completed_debug)
assert output.get('1.0', 'end-1c') == previous
menu.invoke('Close project')
wait(lambda: not app.job and not app.session.project)
assert not app.completed_debug and app.after_debug is None

# Exercise the actual key binding, including Tk's following 'all' bindtag.
project('Keys', template='Multi-file application')
app.build_choices['Build type'].invoke('Release')
app.menus['Debug'].invoke('Start debugging')
root.update()
prompt = root.grab_current()
assert prompt.title() == 'Switch to Debug?'
prompt.winfo_children()[-1].winfo_children()[0].invoke()
assert app.session.plan.build_type == 'Release' and not app.job
app.editors[0].text.focus_force()
root.update()
app.editors[0].text.event_generate('<F6>')
root.update()
accept = root.grab_current().winfo_children()[-1].winfo_children()[1]
assert accept.cget('text') == 'Switch to Debug and start'
accept.invoke()
assert app.session.plan.debuggable
wait(lambda: app.ready)
assert hint.winfo_viewable()
editor = app.editors[0].text
editor.focus_force()
root.update()
editor.event_generate('<F10>')
wait(lambda: app.ready)
assert root.tk.call('grab', 'current') == '', 'F10 activated the menu'
assert 'next' in app.views['Debugger'].get('1.0', 'end')
assert not hint.winfo_manager()
if not app.completed_debug:
    app.send('continue')
    wait(lambda: app.completed_debug and app.ready)
app.buttons['Run'].invoke()
wait(lambda: app.job is None)
assert app.session.console.strip() == '42'
assert 'finished successfully' in app.status.get()
app.start('debug')
wait(lambda: app.ready)
app.send('continue')
wait(lambda: app.ready and app.completed_debug)
debug_menu.invoke('Edit')
wait(lambda: not app.job)
app.close_project()

project('Editing')
edit('  PRINT 1\n\n  PRINT 2\nPRINT 3\n')
t = app.editors[0].text
t.tag_add('sel', '1.0', '4.0')
app.menus['Edit'].invoke('Toggle comment')
root.update()
assert t.get('1.0', '2.0') == "  ' PRINT 1\n"
app.menus['Edit'].invoke('Toggle comment')
root.update()
assert t.get('1.0', '4.0') == '  PRINT 1\n\n  PRINT 2\n'
from studio_basic import indentation
assert indentation('    END IF', '  ', '  IF x THEN\n') == ('  END IF', '  ')
assert indentation('  NEXT i', '  ', '  FOR i=1 TO 2\n') == ('  NEXT i', '  ')
assert indentation('CASE 3', '  ', 'SELECT CASE x\n') == ('  CASE 3', '    ')
run('1\n2\n3')
app.close_project()
project('Navigate', template='Multi-file application')
edit('PRINT TWICE(21)  \' twice\nPRINT "twice"\n')
t = app.editors[0].text
t.mark_set('insert', '1.8')
app.code.references()
assert len(app.code.matches) == 2, app.code.matches
app.code.signature()
assert app.status.get() == 'FUNCTION twice(n)'
app.code.definition()
root.update()
assert app.session.active == 1
from studio_basic import completions
assert 'twice' in completions(app.session.buffers, 'TW')
app.tabs.select(0)
root.update()
edit('PRINT MID$(')
t.mark_set('insert', '1.end')
app.code.signature()
assert app.status.get().startswith('MID$(')
edit('PRINT TWICE(21)')
run('42')
app.close_project()
project('Diagnostics', template='Multi-file application')
edit('PRINT twice(1,2)')
app.start('run')
wait(lambda: not app.job)
assert 'expects 1 argument' in app.session.issues[0].message, app.session.build
assert app.session.issues[0].col == 7
edit('DIM temperature\nPRINT temprature\nPRINT unknown\n')
app.start('build')
wait(lambda: not app.job)
assert [d.row for d in app.session.issues] == [2, 3], app.session.build
assert "Did you mean 'temperature'" in app.session.build
edit('PRINT twice(21)')
run('42')
app.close_project()
project('Input')
edit('INPUT "Number? ";n\nPRINT n+1\n')
assert app.live_mode.get()
for mode, value, expected in [('run', '0', '1'), ('debug', '76', '77'),
                              ('debug', 'bad', 'expected a number'), ('debug', None, 'end of input'), ('run', None, 'end of input')]:
    app.start(mode)
    if mode == 'debug':
        wait(lambda: app.ready)
        app.send('continue')
    wait(lambda: app.live)
    if value is None:
        app.console_action('eof')
    else:
        app.entry.insert(0, value)
        app.command(None)
    wait(lambda: not app.job or app.ready)
    wait(lambda: expected in app.views['Console'].get('1.0', 'end'))
    if mode == 'debug' and value is None:
        app.send('restart')
        wait(lambda: app.ready)
        app.send('continue')
        wait(lambda: app.live)
        app.entry.insert(0, '87')
        app.command(None)
        wait(lambda: app.ready)
        assert '88' in app.views['Console'].get('1.0', 'end')
    if app.job:
        app.stop()
        wait(lambda: not app.job)
app.stdin.insert('1.0', '77')
run('Number? 78')
app.close_project()
project('Language')
path = app.session.path
assert '"basic"' in path.read_text()
app.close_project()
app.load(path)
dialog = app.request_file()
assert dialog.kind.get() == 'BASIC source'
assert not dialog.options[1].winfo_manager()
dialog.kind.set('C header')
assert dialog.options[2].winfo_manager()
dialog.kind.set('BASIC source')
dialog.name.set('compute.bas')
dialog.create()
assert (path.parent/'compute.bas').exists()
app.close_project()
with patch('studio_settings.filedialog.askopenfilenames', return_value=[str(path.parent/'main.bas')]):
    project('Imported', template='Import existing files')
assert app.session.language == 'basic'
app.close_project()
project('Copied', template='Copy an example')
assert app.session.language == 'basic'
app.close_project()
project('Inspection')
floating = subprocess.check_output([Path(sys.argv[1])/'cvm', '--float-support']).strip() == b'enabled'
edit('DIM temp AS ' + ('DOUBLE' if floating else 'FIXED') + ' = 20\nDIM samples(2)\n'
     'FOR i=1 TO 2\nIF i=1 THEN\nsamples(i)=1\nELSE\nsamples(i)=2\nEND IF\nNEXT\nPRINT i\n')
editor = app.editors[0].text
editor.mark_set('insert', '3.0')
app.breakpoints()
app.start('debug')
wait(lambda: app.ready and app.active_points)


def command(text):
    app.send(text)
    wait(lambda: app.ready)


command('continue')
pane = app.views['Debugger']
summary = pane.get('1.0', 'end')
assert summary.count('Paused · main.bas, line 1') <= 1
assert 'Paused at breakpoint' in summary and 'main.bas, line 3' in summary, summary
assert 'FOR i=1 TO 2' in summary
assert 'PC ' not in app.status.get()
def visible_debug():
    return pane.tk.call(pane._w, 'get', '-displaychars', '1.0', 'end')

banner = 'instructions, type help for commands'
assert banner in summary and banner not in visible_debug()
assert 'Paused at breakpoint' in visible_debug()
reason = app.status.get()
pauses = visible_debug().count('Paused')
for inspection in ('disable 1', 'observe i', 'unobserve', 'enable 1'):
    command(inspection)
    assert app.status.get() == reason and 'Hits 1' in reason
    assert visible_debug().count('Paused') == pauses
app.inspector.transcript('Error: instruction limit reached\n')
assert 'instruction limit reached' in visible_debug()
assert pane.tag_ranges('vm') and pane.tk.getboolean(pane.tag_cget('vm', 'elide'))
app.menus['Debug'].invoke('Show VM details')
assert not pane.tk.getboolean(pane.tag_cget('vm', 'elide'))
assert '-> pc' in visible_debug() and banner in visible_debug()
app.menus['Debug'].invoke('Show VM details')
assert any('samples = array[3]' in s for s in app.locals), app.locals
command('observe temp * 1.8 + 32')
assert app.inspector.boxes['probe'].get(0).endswith('68'), app.inspector.boxes['probe'].get(0)
command('observe temp / 0')
assert 'divisor' in app.inspector.boxes['probe'].get(1)
for line in (4, 5, 9, 3):
    command('next')
    assert 'Hits 1' not in app.status.get()
    assert str(editor.tag_ranges('current')[0]).split('.')[0] == str(line), editor.tag_ranges('current')
command('continue')
command('continue')
assert not editor.tag_ranges('current')
app.stop()
wait(lambda: not app.job)
app.close_project()
# Run pacing changes wall time and intermediate visibility only.
project('PacedBlink', 'Pico 2 (Simulator)', 'Blink LED')
indicator = app.pico_indicator
assert indicator.winfo_viewable()
assert indicator.itemcget(indicator.caption, 'text') == 'GP25  —'
items = indicator.find_all()
assert not app.realtime.get() and app.pace.winfo_manager()
assert app.advanced_toggle.winfo_viewable()
assert not app.instruments.bar.winfo_manager() and not app.clock_label.winfo_manager()
recording = app.instruments.enabled.get()
for expanded in (True, False):
    app.advanced_toggle.invoke()
    root.update()
    assert bool(app.instruments.bar.winfo_viewable()) == expanded
    assert bool(app.clock_label.winfo_viewable()) == expanded
    assert indicator.winfo_viewable() and app.pace.winfo_viewable()
    assert app.instruments.enabled.get() == recording
blink_output = 'LED on\nLED off\nLED on\nLED off'
run(blink_output)
final = app.session.snapshot[:]
app.pace.invoke()
started = time.monotonic()
app.start('run')
assert app.job.realtime and app.pace.instate(['disabled'])
wait(lambda: app.job and app.led.cget('text').endswith('LED on'))
assert indicator.itemcget(indicator.caption, 'text') == 'GP25  HIGH'
lit = indicator.itemcget(indicator.lamp, 'fill')
wait(lambda: not app.job)
assert time.monotonic() - started >= .95
assert indicator.itemcget(indicator.caption, 'text') == 'GP25  LOW'
assert indicator.itemcget(indicator.lamp, 'fill') != lit
assert items == indicator.find_all()
assert app.session.console.strip() == blink_output and app.session.snapshot == final
app.start('debug')
assert not app.job.realtime
wait(lambda: app.ready)
editor = app.editors[0]
editor.text.mark_set('insert', '7.0')
editor.toggle(None)
wait(lambda: app.ready)
tree = app.inspector.points.tree
for turn in range(2):
    if turn:
        command('restart')
        assert not output.get('1.0', 'end-1c')
    assert tree.set(tree.get_children()[0], 'hits') == '0'
    for hit in range(1, 5):
        command('continue')
        assert tree.set(tree.get_children()[0], 'hits') == str(hit)
        assert list(app.hit_totals.values()) == [4 * turn + hit]
        assert f'Hits {hit} · blink.bas, line 7' in app.status.get(), app.status.get()
        app.logs.select(output)
        root.update()
    command('continue')
    assert output.get('1.0', 'end').strip() == blink_output
app.stop()
wait(lambda: not app.job)
edit('PRINT "waiting"\nDELAY_MS 60000\n')
app.start('run')
wait(lambda: 'waiting' in app.views['Console'].get('1.0', 'end'))
app.stop()
wait(lambda: not app.job)
assert app.pace.instate(['!disabled'])
app.close_project()
project('UnpacedDesktop')
assert not app.pace.winfo_ismapped()
assert not app.advanced_toggle.winfo_ismapped()
app.start('run')
assert not app.job.realtime
wait(lambda: not app.job)
app.close_project()
app.realtime.set(False)
project('Detect', 'Pico 2 (Simulator)')
edit('REM OLED_INIT(61)\nPRINT "OLED_PAGE()"\nPRINT tmp102_available()\n')
run('OLED_PAGE()\n0')
assert 'TMP102 missing' in app.session.build, app.session.build
settings = Settings(app)
settings.detect_devices()
assert settings.devices['tmp102'].get() and not settings.devices['ssd1306'].get()
settings.apply()
run('OLED_PAGE()\n1')
app.close_project()
project('Sensor', 'Pico 2 (Simulator)', 'TMP102 thermometer')
run('Temperature: 23.0000 C')
app.close_project()
from studio_session import create
app.load(create('basic-files', Path(home.name)/'Read example'))
run('Cannot read project.json. Check host file access.')
app.allow_files.set(True)
run('First line: {')
app.close_project()
app.load(create('basic-input', Path(home.name)/'Console example'))
app.stdin.insert('1.0', '2')
run('Minutes? 120 seconds')
app.close_project()
from studio_help import manual
book = manual(app, 'basic', 'alphabetical-built-in-function-reference')
root.update()
assert book.winfo_viewable()
book.destroy()
root.destroy()

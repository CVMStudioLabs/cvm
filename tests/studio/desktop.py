"""Exercise the installed desktop using the real native SDK and disposable copies."""
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import tkinter as tk
from unittest.mock import patch

BIN = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(BIN))
from studio_desktop import Desktop
from studio_session import Session, create, new_project
from studio_settings import Settings, Wizard, load_theme
from cvmproject import SDK, VERSION

commands = [[sys.executable, BIN/name] for name in ('cvmstudio', 'cvmlab')]
if sys.platform == 'win32':
    commands.append([sys.executable, BIN/'studio_build.py'])
else:
    commands.extend([[BIN/'cvmcc'], [BIN/'cvmar']])
for args in commands:
    assert subprocess.check_output([*args, '--version'], text=True).strip() == 'CVM ' + VERSION, args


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
    args = Session(create("desktop", base/"args"))
    args.buffers[0].text = (SDK/"examples/desktop/arguments.c").read_text()
    assert args.execute("run", arguments='"two words"') == "Guest exit 0", args.build
    assert args.console.strip() == "two words"
    # Exercise the same archive on all desktop hosts, including the Windows bridge.
    for name in ('words', 'heap', 'scan_numbers', 'sort', 'calendar', 'terminate'):
        sample = Session(create('desktop', base/('runtime-' + name)))
        sample.buffers[0].text = (SDK/'examples/libc'/f'{name}.c').read_text()
        result = sample.execute('run', input_data=b'one two\nthree')
        assert result == 'Guest exit 0', (name, result, sample.build, sample.runtime)
        if name == 'words':
            assert sample.console.strip() == 'lines=1 words=3 bytes=13', sample.console
        if name == 'terminate':
            assert sample.console == 'BA', sample.console
    if subprocess.check_output([BIN/'cvm', '--float-support'], text=True).strip() == 'enabled':
        for name in ('calls', 'trig', 'parts', 'domain', 'format', 'scan', 'decimal', 'hypotenuse'):
            sample = Session(create('desktop', base/('float-' + name)))
            sample.update(dict(sample.data, build=dict(sample.data['build'], libraries=['guest', 'm'])))
            sample.buffers[0].text = (SDK/'examples/float'/f'{name}.c').read_text()
            result = sample.execute('run')
            assert result == 'Guest exit 0', (name, result, sample.build, sample.runtime)
    for library in ('fixed', 'fixed_hal'):
        for name in ('temperature', 'scale', 'logarithm', 'rotation', 'ranges'):
            sample = Session(create('desktop', base/(library + '-' + name)))
            sample.update(dict(sample.data, build=dict(sample.data['build'], libraries=[library])))
            sample.buffers[0].text = (SDK/'examples/fixed'/f'{name}.c').read_text()
            result = sample.execute('run')
            assert result == 'Guest exit 0', (name, result, sample.build, sample.runtime)
            if name == 'temperature':
                assert sample.console.strip() == '23.75 74.75', sample.console
    theme = base/'theme.json'
    theme.write_text('{"keyword":"#102030", "font_size":12}')
    assert load_theme(theme)['keyword'] == '#102030'
    for invalid in ('{"font_size":-5}', '{"bogus":1}', '{"text":"red"}',
                    '{"text":"#123456","text":"#112233"}'):
        theme.write_text(invalid)
        try:
            load_theme(theme)
        except ValueError:
            continue
        raise AssertionError('invalid theme accepted')
    import studio_workspace as workspace
    workspace.user_directory = lambda: base/'private'
    import studio_session, studio_modules, studio_settings
    studio_session.user_directory = studio_modules.user_directory = workspace.user_directory
    studio_settings.user_directory = workspace.user_directory
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    app = Desktop(root, load_theme(SDK/'themes/dark.json'))
    assert workspace.fit_window('990x610+1800+100', 1280, 800) == '990x610'
    assert workspace.fit_window('990x610-50+0', 1280, 800) == '990x610'
    assert workspace.fit_window('990x610+20+30', 1280, 800) == '990x610+20+30'
    assert workspace.fit_window('1920x1080', 1280, 800) == '1250x720'
    assert workspace.fit_window(None, 1280, 800) == '1150x720'
    root.geometry('925x580')
    root.update()
    workspace.remember(app)
    window_file = workspace.user_directory()/'windows.json'
    saved = workspace.read_state(window_file)
    assert saved['geometry'].startswith('925x580') and not saved['maximized'], saved
    reopened = tk.Toplevel(root)
    restored = workspace.WindowSize(reopened, saved)
    root.update()
    assert (reopened.winfo_width(), reopened.winfo_height()) == (925, 580)
    with patch.object(reopened, 'state', return_value='zoomed'):
        restored.x11 = False
        assert restored.snapshot() == dict(geometry=restored.normal, maximized=True)
    with patch.object(reopened, 'state', return_value='iconic'):
        assert restored.snapshot()['maximized']
    reopened.destroy()
    # Old preferences have no folder key. Saving a new location takes
    # effect immediately and must not transfer a personal path on export.
    private = workspace.user_directory()/'preferences.json'
    workspace.save_json(private, {'indent': 3, 'reopen': True})
    assert workspace.preferences()['startup'] == 'Restore workspace'
    workspace.save_json(private, {'indent': 3})
    prefs = workspace.Preferences(app)
    location = prefs.values['project_directory']
    assert location.get() == '~/CVM' and prefs.collect()['indent'] == 3
    assert workspace.project_directory(location.get()) == Path.home()/'CVM'
    for invalid in ('', 'relative/path', str(private), str(SDK/'examples/desktop')):
        location.set(invalid)
        with patch('studio_workspace.messagebox.showerror') as error:
            prefs.save()
            error.assert_called_once()
        assert app.prefs['project_directory'] == '~/CVM'
    projects = base/'my projects'
    with patch('studio_workspace.filedialog.askdirectory', return_value=str(projects)):
        prefs.browse()
    prefs.save()
    assert workspace.preferences()['project_directory'] == str(projects)
    assert not projects.exists()
    with patch('studio_desktop.filedialog.asksaveasfilename', return_value='') as choose:
        app.new('desktop')
        assert choose.call_args.kwargs['initialdir'] == projects
    assert projects.is_dir()
    with patch('studio_desktop.filedialog.askopenfilename', return_value='') as choose:
        app.open()
        assert choose.call_args.kwargs['initialdir'] == projects
    root.geometry('850x560')
    root.update()
    assert app.welcome.winfo_ismapped() and not app.layout.winfo_ismapped()
    assert not app.sim.winfo_viewable() and not app.logs.winfo_viewable()
    from tkinter import ttk
    examples = root.nametowidget(app.menus['File'].entrycget('Open examples', 'menu'))
    for category, language, prefix in [('Displays', 'C', ''), ('BASIC', 'BASIC', 'basic-')]:
        group = root.nametowidget(examples.entrycget(category, 'menu'))
        for key, title in [('graphics', 'OLED graphics'), ('readout', 'OLED sample readings')]:
            with patch.object(app, 'example') as open_example:
                suffix = 'c' if language == 'C' else 'bas'
                group.invoke(f'{title} in {language} ({key}.{suffix})')
                open_example.assert_called_once_with(prefix + key)
    start_panel = app.welcome.history.master.winfo_children()[0]
    from cvmproject import SOURCES
    actions = [b for b in start_panel.winfo_children() if isinstance(b, ttk.Button)]
    assert all(b.winfo_ismapped() and b.winfo_y()+b.winfo_height() <= start_panel.winfo_height()
               for b in actions) and len(actions) == 8 + int(".bas" in SOURCES)
    assert app.welcome.demo.winfo_ismapped()
    canvas = start_panel.master.master.master
    assert isinstance(canvas, tk.Canvas)
    root.geometry('850x560')
    root.update()
    canvas.yview_moveto(1)
    root.update()
    assert actions[-1].winfo_rooty() + actions[-1].winfo_height() <= canvas.winfo_rooty() + canvas.winfo_height()
    canvas.yview_moveto(0)
    app.welcome.setup()
    setup = next(w for w in root.winfo_children() if isinstance(w, workspace.Preferences))
    assert setup.save_target
    setup.destroy()
    assert app.menus['Build'].entrycget('Build type', 'state') == 'disabled'
    app.build_choices['Build type'].invoke('Release')
    actions[0].invoke()
    root.update()
    assert 'Hello, world!' in app.editors[0].buf.text
    assert 'int main(void)' in app.editors[0].buf.text
    run('run')
    assert app.session.console.strip() == 'Hello, world!'
    assert app.status.get() == 'Program finished successfully · exit code 0'
    tabs = app.tabs
    # Click the themed close element itself, independent of platform font metrics.
    hit = next((x, y) for y in range(1, min(tabs.winfo_height(), 65), 2)
               for x in range(1, min(tabs.winfo_width(), 350), 2)
               if tabs.identify(x, y) == 'documentclose')
    tabs.event_generate('<Button-1>', x=hit[0], y=hit[1])
    root.update()
    assert not app.editors
    app.menus['File'].invoke('New header file')
    root.update()
    assert app.editors[0].buf.path.suffix == '.h' and not app.editors[0].buf.text
    assert app.buttons['Run'].instate(['disabled'])
    app.close_files()
    app.prefs['template'] = 'Hello World'
    app.new_file()
    root.update()
    run('run')
    assert app.session.console.strip() == 'Hello, world!'
    app.close_files()
    (workspace.user_directory()/'template.c').write_text('int main(void) { return 21; }')
    app.prefs['template'] = 'Custom'
    app.new_file()
    root.update()
    run('run')
    assert app.status.get().endswith('exit code 21')
    app.close_files()
    app.prefs['template'] = 'Empty file'
    app.menus['File'].invoke('New file')
    root.update()
    assert app.side.winfo_viewable() and not app.project_settings.winfo_viewable()
    assert not app.visible(app.right) and not app.visible(app.lower)
    app.input_button.invoke()
    root.update()
    assert app.host.winfo_viewable() and not app.locals_panel.winfo_viewable()
    app.menus['View'].invoke('Target and locals')
    def output_names():
        return {app.logs.tab(p, 'text') for p in app.logs.tabs()
                if app.logs.tab(p, 'state') == 'normal'}

    assert output_names() == {'Build', 'Console', 'Problems'}
    first = app.editors[0]
    first.text.insert('1.0', 'int main(void) { return 0 }')
    root.update()
    app.menus['Build'].invoke('Check buffers')
    wait(lambda: not app.code.busy)
    assert app.logs.select() == str(app.problems) and app.session.issues
    assert 'Check' in output_names()
    first.text.delete('1.0', 'end')
    root.update()
    assert not app.problem_tree.get_children()
    assert app.copy_issue.instate(['disabled'])
    assert not app.problem_text.get('1.0', 'end-1c')
    first.text.insert('1.0', 'int main(void) { return 0; }')
    root.update()
    run('run')
    assert app.status.get() == 'Program finished successfully · exit code 0' and first.buf.dirty
    app.start('debug')
    wait(lambda: app.ready or not app.job)
    assert app.ready and first.text.tag_ranges('current'), app.status.get()
    assert app.values.winfo_viewable() and app.values.winfo_height() > 20
    assert output_names() == {'Console', 'Debugger', 'Stack', 'Breakpoints', 'Watches'}
    assert not app.sim.winfo_viewable()
    app.stop()
    wait(lambda: not app.job)
    assert not app.visible(app.right) and not app.locals_panel.winfo_viewable()
    assert app.visible(app.lower)
    assert root.focus_lastfor() == first.text
    assert output_names() == {'Build', 'Console', 'Problems'}
    projects.rmdir()
    saved = projects/'standalone.c'
    with patch('studio_desktop.filedialog.asksaveasfilename', return_value=str(saved)):
        assert app.save_file()
    assert projects.exists()
    assert saved.read_text() == first.buf.text and not first.buf.untitled
    with patch('studio_desktop.filedialog.askopenfilename', return_value=str(saved)) as picker:
        app.menus['File'].invoke('Open file…')
        assert picker.call_args.kwargs['filetypes'][0][1] == '*.c *.bas *.h'
    (projects/'answer.h').write_text('#include "nested.h"\n')
    nested = projects/'nested.h'
    nested.write_text('#define OLD_VALUE 3\n')
    app.open_file(nested)
    app.editors[1].text.replace('1.0', 'end', '#define ANSWER 42\n')
    app.tabs.select(0)
    first.text.insert('1.0', '#include "answer.h"\n')
    first.text.replace('2.0', '2.end', 'int main(void) { return ANSWER; }')
    root.update()
    app.code.start()
    wait(lambda: not app.code.busy)
    assert 'main' in app.code.symbols, app.views['Check'].get('1.0', 'end')
    assert 'OLD_VALUE' in nested.read_text()
    with patch('studio_desktop.messagebox.askokcancel', return_value=False) as ask:
        app.start('run')
        assert ask.called and not app.job and '3' in nested.read_text()
    with patch('studio_desktop.messagebox.askokcancel', return_value=True):
        run('run')
    assert '42' in nested.read_text()
    app.close_files('others')
    assert app.status.get() == 'Program finished · exit code 42', app.session.build
    run('build')
    assert app.session.artifact.exists()
    assert not (projects/'build').exists() and not (projects/'.cvmstudio').exists()
    assert len(app.editors) == 1 and not (projects/'project.json').exists()
    with patch('studio_desktop.messagebox.askokcancel', return_value=False) as warning:
        app.convert_file()
        warning.assert_called_once()
    other_source = base/'other'/saved.name
    other_source.parent.mkdir()
    other_source.write_text('int main(void){return 1;}')
    app.arguments.insert(0, 'private args')
    app.stdin.insert('1.0', 'private input')
    app.live_mode.set(True)
    app.mode.set('Release')
    app.configure()
    app.open_file(other_source)
    root.update()
    assert not app.arguments.get() and not app.stdin.get('1.0', 'end-1c')
    assert not app.live_mode.get() and app.mode.get() == 'Debug'
    app.arguments.insert(0, 'second')
    app.allow_files.set(True)
    root.update()
    assert app.tabs.tab(0, 'text') != app.tabs.tab(1, 'text')
    assert app.files.get(0) != app.files.get(1)
    app.tabs.select(0)
    root.update()
    assert app.arguments.get() == 'private args' and app.live_mode.get()
    assert app.stdin.get('1.0', 'end-1c') == 'private input'
    assert app.mode.get() == 'Release' and not app.allow_files.get()
    workspace.remember(app)
    state = (workspace.user_directory()/'windows.json').read_text()
    assert 'private input' not in state and 'private args' not in state
    assert app.status.get() == str(saved.resolve()) and 'my projects/' in root.title()
    app.close_files('others')
    app.new_file()
    app.editors[1].text.insert('1.0', 'new')
    first.text.insert('1.0', 'changed')
    root.update()
    with patch('studio_desktop.messagebox.askyesnocancel', side_effect=[False, None]):
        app.close_files('all')
    assert len(app.editors) == 2 and all(e.buf.dirty for e in app.editors)
    with patch('studio_desktop.messagebox.askyesnocancel', return_value=False):
        app.close_files('all')
    assert not app.editors and saved.read_text().startswith('#include')
    root.update()
    assert app.welcome.winfo_ismapped()
    recent = [b for b in app.welcome.history.winfo_children() if isinstance(b, ttk.Button)]
    assert any(saved.name in b.cget('text') for b in recent)
    root.geometry('1150x750')
    app.new_file()
    app.editors[0].text.insert('1.0', 'int main(void) { return 17; }')
    root.update()
    with patch.object(app, 'choose_project_folder', return_value=str(base/'converted')):
        app.convert_file()
    assert app.session.project
    app.open_file(saved)
    app.close_files('others')
    assert app.session.buffers[0] not in app.session.documents
    app.start('debug')
    wait(lambda: app.ready or not app.job)
    assert app.ready and app.session.buffers[0] in app.session.documents
    app.stop()
    wait(lambda: not app.job)
    app.open_file(saved)
    run('run')
    assert app.status.get() == 'Program finished · exit code 17'
    app.start('run', current=True)
    wait(lambda: not app.job)
    assert app.status.get() == 'Program finished · exit code 42'
    app.close_project()
    assert not app.session.project and app.session.documents[0].path.samefile(saved)
    assert app.project_settings.instate(['disabled'])
    assert app.file_paths[0].samefile(saved)
    app.editors[0].text.mark_set('insert', '2.4')
    app.editors[0].points = {2}
    workspace.remember(app)
    app.history = workspace.read_state(workspace.user_directory()/'windows.json')
    app.close_files()
    workspace.reopen(app)
    assert app.editors[0].points == {2} and app.editors[0].text.index('insert') == '2.4'
    app.new_file()
    app.close_files('others')
    assert len(app.editors) == 1 and app.editors[0].buf.untitled
    import studio_editing as editing
    draft = app.editors[0]
    draft.text.insert('1.0', '/* recovered */')
    root.update()
    editing.checkpoint(app)
    backup = editing.recovery_file(draft)
    record = backup.read_bytes()
    with patch('studio_desktop.messagebox.askyesnocancel', return_value=False):
        app.close_files()
    assert not backup.exists()
    backup.write_bytes(record)
    with patch('studio_editing.messagebox.askyesno', return_value=True):
        editing.recover_drafts(app)
    root.update()
    assert app.editors[0].buf.text == '/* recovered */' and app.editors[0].buf.dirty
    with patch('studio_desktop.messagebox.askyesnocancel', return_value=False):
        app.close_files()
    for target, kind, expected in [('Desktop VM', 'Multi-file application', '42'),
                                   ('Pico 2 (Simulator)', 'Blink LED', 'LED on')]:
        wizard = Wizard(app)
        wizard.name.set('Basic ' + kind)
        wizard.target.set(target)
        wizard.language.set('BASIC')
        wizard.template.set(kind)
        wizard.choose()
        root.update()
        assert app.editors[0].buf.path.suffix == '.bas'
        assert app.editors[0].text.tag_ranges('keyword')
        run('run')
        assert expected in app.session.console, app.session.build
        app.close_files()
    wizard = Wizard(app)
    root.update()
    assert Path(wizard.location.get()) == projects
    assert wizard.language.get() == 'BASIC'
    wizard.language.set('C')
    wizard.target.set('Pico 2 (Simulator)')
    for kind in ('Empty project', 'Import existing files', 'Multi-file application'):
        wizard.template.set(kind)
        assert wizard.target.get() == 'Pico 2 (Simulator)'
    assert 'Digital thermometer' in wizard.fields['Template']['values']
    wizard.name.set('First converter')
    wizard.template.set('Multi-file application')
    wizard.target.set('Desktop VM')
    wizard.mode.set('Debug')
    wizard.choose()
    root.update()
    assert app.session.path.parent.samefile(projects/'First converter')
    assert len(app.session.buffers) == 3
    run('run')
    assert app.session.console.strip() == '7 minutes = 420 seconds'
    assert not any(isinstance(child, Settings) for child in root.winfo_children())
    main_editor = app.editors[0]
    main_editor.points = {11}
    app.start('debug')
    wait(lambda: app.ready)
    assert app.logs.select() == str(app.views['Debugger'])
    app.show_output(app.views['Console'])
    root.update()
    app.buttons['Continue'].invoke()
    wait(lambda: app.ready)
    assert app.logs.select() == str(app.views['Console'])
    assert 'duration = 7' in app.values.get(0, 'end')
    command('step')
    assert app.logs.select() == str(app.views['Console'])
    assert app.session.active == 1
    command('delete #1')
    main_editor.points.clear()
    converter = app.editors[1]
    app.tabs.select(converter.frame)
    root.update()
    converter.text.mark_set('insert', '10.0')
    app.menus['Debug'].invoke('Toggle breakpoint')
    wait(lambda: app.ready)
    points = app.inspector.points
    box = points.tree
    assert box.set(box.get_children()[0], 'location') == 'convert.c:10'
    assert box.set(box.get_children()[0], 'hits') == '0'
    from types import SimpleNamespace
    app.logs.select(points)
    root.update()
    box.selection_set(box.get_children()[0])
    box.focus_force()
    root.update()
    for expected in ('disabled', 'enabled'):
        box.event_generate('<space>')
        wait(lambda: app.ready)
        assert converter.states[10] == expected
        assert box.selection() == box.get_children()
        assert box.focus() == box.selection()[0] and root.focus_get() == box
    app.buttons['Continue'].invoke()
    wait(lambda: app.ready)
    assert 'result = 420' in app.values.get(0, 'end')
    command('frame 1')
    assert 'duration = 7' in app.values.get(0, 'end')
    app.tabs.select(0)
    root.update()
    app.menus['Debug'].invoke('Return to current instruction')
    wait(lambda: app.ready)
    assert app.session.active == 1
    command('observe result + 1')
    assert app.inspector.boxes['probe'].get(0).endswith('421')
    command('set result = 421')
    assert app.inspector.boxes['probe'].get(0).endswith('422')
    app.breakpoints()
    wait(lambda: app.ready)
    assert not app.active_points and not converter.points
    app.show_output(app.inspector.boxes['frame'])
    command('finish')
    assert app.logs.select() == str(app.inspector.boxes['frame'])
    assert app.session.active == 0
    command('c')
    assert app.logs.select() == str(app.inspector.boxes['frame'])
    assert 'exit code 0' in app.status.get(), app.status.get()
    wait(lambda: '421 seconds' in app.views['Console'].get('1.0', 'end'))
    command('restart')
    app.stop()
    wait(lambda: not app.job)
    from studio_modules import NewModule
    app.menus['File'].invoke('New file')
    module = next(child for child in root.winfo_children() if isinstance(child, NewModule))
    module.name.set('display')
    module.kind.set('Source and header')
    module.create()
    root.update()
    folder = app.session.path.parent
    assert '#include "display.h"' in (folder/'display.c').read_text()
    assert '#ifndef DISPLAY_H' in (folder/'display.h').read_text()
    assert len(app.session.buffers) == 5
    run('run')
    assert '420 seconds' in app.session.console
    display = next(e for e in app.editors if e.buf.path.name == 'display.c')
    display.text.insert('end', '\n/* café */ int main(void) { return 0; }\n')
    root.update()
    run('build')
    assert {i.path.name for i in app.session.issues} == {'main.c', 'display.c'}, app.session.build
    assert 'duplicate symbol: main' in app.status.get(), app.status.get()
    assert len(app.problem_tree.get_children()) == 2
    assert 'duplicate symbol: main' in app.problem_text.get('1.0', 'end')
    app.copy_issue.invoke()
    assert root.clipboard_get() == app.problem_text.get('1.0', 'end-1c')
    assert 'display.c:' in root.clipboard_get()
    assert app.session.issues[0].path == display.buf.path
    assert app.session.issues[0].col == 17
    assert display.text.get('insert', 'insert wordend') == 'main'
    app.next_error()
    root.update()
    assert app.editors[app.session.active].buf.path.name == 'main.c'
    assert 'main.c:' in app.problem_text.get('1.0', 'end')
    assert main_editor.text.index('insert') == '8.4'
    display.text.edit_undo()
    root.update()
    run('rebuild')
    assert app.session.artifact.is_file()
    assert app.explorer.tree.get_children('outputs')
    collision = app.request_file()
    collision.name.set('main')
    collision.kind.set('Source and header')
    with patch('studio_modules.messagebox.showerror') as error:
        collision.create()
        assert error.called and not (folder/'main.h').exists()
    collision.destroy()
    template = workspace.user_directory()/'module-header.txt'
    template.write_text('$begin/* $file $module $guard */\n$end')
    custom = app.request_file('.h')
    custom.name.set('custom')
    custom.guards.set(False)
    custom.member.set(False)
    custom.create()
    root.update()
    assert (folder/'custom.h').read_text() == '/* custom.h custom CUSTOM_H */\n'
    assert len(app.session.buffers) == 5
    template.unlink()
    additions = [folder/'extra.h', folder/'extra.c']
    for item in additions:
        item.write_text('/* extra */')
    with patch('studio_desktop.filedialog.askopenfilenames', return_value=list(map(str, additions))):
        app.manage('add')
    root.update()
    assert all(path in [b.path for b in app.session.buffers] for path in additions)
    app.example('parts')
    root.update()
    original = projects/'parts'/'main.c'
    assert app.session.path.samefile(original.parent/'project.json')
    app.editors[0].text.insert('1.0', '/* private edit */\n')
    root.update()
    assert app.save()
    app.example('parts')
    assert app.session.buffers[0].text.startswith('/* private edit */')
    prefs = workspace.Preferences(app)
    portable = base/'editor.json'
    with patch('studio_workspace.filedialog.asksaveasfilename', return_value=str(portable)):
        prefs.export_file()
    assert 'project_directory' not in workspace.read_state(portable)
    other = base/'other folder'
    prefs.values['project_directory'].set(str(other))
    with patch('studio_workspace.filedialog.askopenfilename', return_value=str(portable)):
        prefs.import_file()
    prefs.save()
    app.example('parts')
    assert app.session.path.samefile(other/'parts/project.json')
    assert not app.session.buffers[0].text.startswith('/* private edit */')
    assert original.read_text(encoding='utf-8').startswith('/* private edit */')
    prefs = workspace.Preferences(app)
    prefs.fill(workspace.DEFAULTS)
    prefs.save()
    assert app.prefs['project_directory'] == '~/CVM'
    # Test the installed runner, including native Windows and macOS packaging.
    export_label = 'Build standalone executable…'
    menu = app.menus['Build']
    for example, expected in [('desktop', 'Hello from the desktop VM!'),
                              ('basic-desktop', 'Sum of squares = 55')]:
        app.load(create(example, base/('Export ' + example)))
        root.update()
        app.menu_states(True)
        assert menu.entrycget(export_label, 'state') == 'normal'
        with patch('studio_desktop.filedialog.asksaveasfilename', return_value=''):
            menu.invoke(export_label)
            assert not app.job
        dest = base/(example + (' export.exe' if sys.platform == 'win32' else ' export'))
        with patch('studio_desktop.filedialog.asksaveasfilename', return_value=str(dest)):
            menu.invoke(export_label)
        wait(lambda: not app.job)
        assert dest.is_file(), (app.status.get(), app.session.build)
        assert app.mode.get() == 'Debug'
        assert subprocess.check_output([dest], cwd=base, text=True, timeout=5).strip() == expected
    app.load(create('desktop', base/'link header'))
    root.update()
    app.build_choices['Build type'].invoke('Release')
    header = app.session.path.parent/'inline code.h'
    header.write_text('int missing(void);\nint helper(void) { return missing(); }\n')
    app.editors[0].text.replace('1.0', 'end',
        '#include "inline code.h"\nint main(void) { return helper(); }\n')
    root.update()
    run('build')
    assert app.session.issues and app.session.issues[0].path == header, app.session.build
    target = app.editors[app.session.active]
    assert target.buf.path == header and target.text.index('insert') == '2.26'
    assert app.code.timer is None
    app.load(create('desktop', base/'dependencies'))
    root.update()
    folder = app.session.path.parent
    dep = folder/'value.h'
    dep.write_text('#define OLD 60\n')
    (folder/'nested.h').write_text('#include "value.h"\n')
    app.editors[0].text.replace('1.0', 'end',
        '#include "nested.h"\nint main(void) { return VALUE; }\n')
    app.open_file(dep)
    root.update()
    app.editors[1].text.replace('1.0', 'end', '#define VALUE 30\n')
    root.update()
    app.code.start()
    wait(lambda: not app.code.busy)
    assert 'main' in app.code.symbols
    with patch('studio_desktop.messagebox.askokcancel', return_value=False) as prompt:
        app.start('debug')
        assert prompt.called and not app.job and 'OLD' in dep.read_text()
    with patch('studio_desktop.messagebox.askokcancel', return_value=True):
        run('run')
    assert app.status.get().endswith('exit code 30') and '30' in dep.read_text()
    build_menu = app.menus['Build']
    assert build_menu.entrycget('Build type', 'state') == 'normal'
    app.tabs.select(0)
    root.update()
    app.close_files()
    root.update()
    app.start('debug')
    wait(lambda: app.ready)
    assert app.editors[-1].text.cget('state') == 'disabled'
    assert build_menu.entrycget('Build type', 'state') == 'disabled'
    app.build_choices['Build type'].invoke('Release')
    assert app.session.plan.build_type == 'Debug'
    app.stop()
    wait(lambda: not app.job)
    assert app.editors[-1].text.cget('state') == 'normal'
    app.build_choices['Build type'].invoke('Release')
    assert app.menus['Debug'].entrycget('Start debugging', 'state') == 'normal'
    # Exercise a cross-file stop in each installed Desktop VM template.
    for name, module, statement in [
            ('resistor', 'bands.c', 'ohms /= 10;'),
            ('parts', 'report.c', 'total += cost;'),
            ('maze', 'solve.c', '++search->tail;')]:
        app.load(create(name, base/name))
        root.update()
        editor = next(e for e in app.editors if e.buf.path.name == module)
        row = next(i for i, line in enumerate(editor.buf.text.splitlines(), 1)
                   if statement == line.strip())
        editor.points.add(row)
        app.start('debug')
        wait(lambda: app.ready and not app.pending)
        assert editor.states[row] == 'enabled'
        command('c')
        assert app.tabs.select() == str(editor.frame)
        assert editor.text.index('insert') == '%d.0' % row
        app.stop()
        wait(lambda: not app.job)
    # Close the stopped module and reload the project with that tab closed.
    app.close_files()
    root.update()
    app.load(base/'maze/project.json')
    root.update()
    assert module not in [e.buf.path.name for e in app.editors]
    assert any(module == item[0].name for item in app.inspector.points.rows.values())
    app.start('debug')
    wait(lambda: app.ready and not app.pending)
    command('c')
    assert app.editors[app.session.active].buf.path.name == module
    app.stop()
    wait(lambda: not app.job)
    app.close_files()
    app.breakpoints(True)
    assert not any(b.points for b in app.session.buffers)
    app.load(base/'led/project.json')
    app.menu_states(True)
    assert menu.entrycget(export_label, 'state') == 'disabled'
    run('run')
    assert 'GP25' in app.clock.get() and 'LED on' in app.led.cget('text')
    assert not app.temp_row.winfo_manager() and not app.oled.winfo_manager()
    app.load(create('thermometer', base/'thermometer'))
    root.update()
    assert app.board.get() == 'Pico 2 (Simulator)'
    assert '--ssd1306=0x3d' in app.session.plan.options
    run('run')
    assert app.temp.get() == '27' and '4000 ms' in app.clock.get()
    assert app.temp_row.winfo_manager() and app.oled.winfo_manager()
    view = app.panel_view
    view.open()
    assert '0x3D' in view.caption.get()
    view.zoom.set('5')
    view.draw()
    assert view.scaled.width() == 640
    with patch('studio_oled.filedialog.asksaveasfilename', return_value=str(base/'shot.png')):
        view.save()
    saved = tk.PhotoImage(file=str(base/'shot.png'))
    assert saved.width() == 128 and saved.height() == 64
    assert root.tk.call(str(saved), 'data') == root.tk.call(str(view.image), 'data')
    app.pixels(bytes(1024))
    assert 'Blank' in view.caption.get()
    app.instrument('oled_idle', '1')
    assert 'No frame' in view.caption.get() and view.export.instate(['disabled'])
    view.close()
    assert '-5.0625 C' in app.session.console and any(app.session.pixels)
    app.start('debug')
    wait(lambda: app.ready)
    app.temp.set('-0.0625')
    app.temperature()
    wait(lambda: app.ready)
    assert app.instruments.rows[-1].endswith('0x48 temperature16 -1')
    table = app.instruments.table
    assert any('TMP102' in table.item(i, 'text') and table.set(i, 'value') == '-0.0625 °C'
               for i in table.get_children())
    app.show_output(table)
    command('next')
    assert app.logs.select() == str(table)
    command('c')
    app.send('q')
    wait(lambda: not app.job)
    assert '-0.0625 C' in app.views['Console'].get('1.0', 'end')
    run('build')
    assert app.instruments.dirty and len(app.instruments.rows) == 1
    replay = app.session.path.parent/'edited.trace'
    with patch('studio_sim.filedialog.asksaveasfilename', return_value=str(replay)):
        assert app.instruments.save(True)
    assert replay.read_text().splitlines()[:2] == ['0 0x48 temperature16 368', '0 0x48 temperature16 -1']
    saved = Session(app.session.path)
    saved.update(dict(saved.data, trace=replay.name))
    assert saved.execute('run') == 'Guest exit 0'
    assert '-0.0625 C' in saved.console and 'sensor unavailable' in saved.console
    app.load(saved.path)
    settings = Settings(app)
    settings.devices['tmp102'].set(False)
    settings.devices['ssd1306'].set(False)
    settings.defaults.set(True)
    settings.detect_devices()
    assert settings.devices['tmp102'].get() and settings.devices['ssd1306'].get()
    assert 'GP25' in settings.hardware.cget('text')
    assert settings.entries('libraries') == ['peripherals', 'fixed']
    settings.oled.set('0x3c')
    settings.apply()
    root.update()
    run('run')
    assert '--ssd1306=0x3c' in app.session.plan.options and any(app.session.pixels)
    app.load(path)
    root.update()
    assert app.editors[0].text.cget('background') == app.theme['background']
    run('run')
    assert 'sensor unavailable' in app.views['Console'].get('1.0', 'end'), app.session.build
    assert len(app.session.pixels) == 1024
    app.editors[0].points.add(35)
    app.start('debug')
    wait(lambda: app.ready and not app.pending)
    command('c')
    assert app.editors[0].text.index('insert') == '35.0'
    assert any('sample' in line for line in app.locals)
    app.values.selection_set(next(i for i,v in enumerate(app.locals) if 'sample' in v))
    app.inspector.watch_local()
    wait(lambda: app.ready)
    assert 'sample' in app.inspector.boxes['probe'].get(0)
    command('unobserve')
    boxes = app.inspector.boxes
    assert boxes['frame'].size() and app.inspector.points.rows
    with patch('studio_debug.simpledialog.askstring', return_value='sample + 1556480'), \
         patch('studio_debug.simpledialog.askinteger', return_value=16):
        app.inspector.fixed_watch()
    wait(lambda: app.ready)
    assert 'Q16.16 23.7500' in boxes['probe'].get(0), boxes['probe'].get(0)
    command('unobserve')
    command('observe sample')
    command('set sample = 1')
    assert 'sample = 1' in boxes['probe'].get(0), boxes['probe'].get(0)
    command('unobserve')
    assert not boxes['probe'].size()
    assert 'sample = 1' in app.locals
    command('set sample = 0')
    app.temp.set('31')
    app.temperature()
    wait(lambda: app.ready)
    assert app.temp.get() == '31'
    assert len(app.instruments.table.get_children()) >= 3
    assert app.instruments.rows[-1].endswith('0x4c temperature 31')
    command('gpio 0x20')
    assert app.instruments.rows[-1].endswith('gpio 0x20')
    assert app.instruments.mask == 32
    command('delete #1')
    command('c')
    app.send('q')
    wait(lambda: not app.job)
    assert '31 C' in app.views['Console'].get('1.0', 'end')
    app.load(base/'counter/project.json')
    root.update()
    editor = app.editors[1]
    app.code.start()
    wait(lambda: not app.code.busy)
    assert "advance" in app.code.symbols, app.views["Check"].get("1.0", "end")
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
    assert not app.can_inject() and app.event.instate(['disabled'])
    command('gpio 1')
    assert not app.instruments.rows
    command('restart')
    command('gpio 1')
    command('restart')
    assert not app.instruments.rows and app.instruments.pending[-1][1] == ['0 gpio 1']
    app.stop()
    wait(lambda: not app.job)
    with patch('studio_session.user_directory', return_value=base/'user config'):
        desktop = new_project(base/'my program')
    (desktop.parent/'.cvmstudio/theme.json').write_text('{"background":"#132432"}')
    app.load(desktop)
    root.update()
    from studio_help import manual, manuals
    assert 'studio' in [p.stem for p in manuals()]
    from studio_updates import check
    with patch('tkinter.messagebox.askokcancel', return_value=False), patch('studio_updates.lookup') as lookup:
        check(app, VERSION)
        lookup.assert_not_called()
    license_page = manual(app, 'LICENSE')
    root.update()
    license_text = next(w for w in license_page.winfo_children() if isinstance(w, tk.Text))
    content = license_text.get('1.0', 'end')
    assert 'MIT License' in content and 'Copyright (c) 2026 CVM contributors' in content
    assert 'OTHER DEALINGS IN THE SOFTWARE.' in content
    license_page.destroy()
    guide = manual(app, 'install')
    root.update()
    page = next(w for w in guide.winfo_children() if isinstance(w, tk.Text))
    assert len(page.image_names()) == 2 and 'Your first two runs' in page.get('1.0', 'end')
    guide.destroy()
    help_window = manual(app)
    root.update()
    reader = next(w for w in help_window.winfo_children() if isinstance(w, tk.Text))
    assert len(reader.image_names()) == 18
    assert '#include <stdio.h>' in reader.get('1.0', 'end')

    def follow_link(label):
        index = reader.search(label, '1.0', stopindex='end')
        assert index and 'link' in reader.tag_names(index), label
        reader.see(index)
        root.update()
        x, y, width, height = reader.bbox(index)
        reader.event_generate('<Button-1>', x=x + width//2, y=y + height//2)
        root.update()

    follow_link('Run Blink on hardware')
    assert reader.get('insert', 'insert lineend') == 'Blink on a physical Pico 2'
    follow_link('Build a Pico 2 thermometer')
    assert reader.get('insert', 'insert lineend') == 'Build a Pico 2 thermometer'
    follow_link('First launch')
    assert reader.get('insert', 'insert lineend') == 'First launch'
    follow_link('Build and debug a multi-file project')
    assert reader.get('insert', 'insert lineend') == 'Build and debug a multi-file project'
    follow_link('Debug a shopping list')
    assert reader.get('insert', 'insert lineend') == 'Source debugging'
    follow_link('View full size')
    zoom = next(w for w in help_window.winfo_children() if isinstance(w, tk.Toplevel))
    picture = next(w for w in zoom.winfo_children() if isinstance(w, tk.Canvas))
    assert picture.picture.width() >= 980
    zoom.destroy()
    follow_link('building the SDK')
    assert reader.get('insert', 'insert lineend') == 'Building Studio'
    assert not reader.image_names()
    help_window.destroy()
    app.toggle_panel(app.side)
    assert str(app.side) not in app.layout.panes()
    app.toggle_panel(app.side)
    root.update()
    assert app.board.get() == 'Desktop VM'
    assert app.theme['background'] == '#132432'
    assert app.host.winfo_ismapped() and not app.sim.winfo_viewable()
    editor = app.editors[0]
    assert not app.allow_files.get()
    options = Settings(app)
    options.add_fixed()
    options.add_fixed()
    assert options.entries('libraries') == ['guest', 'fixed']
    options.add_library('fixed_hal')
    assert options.entries('libraries') == ['guest', 'fixed_hal']
    options.add_fixed()
    assert options.entries('libraries') == ['guest', 'fixed']
    options.destroy()
    editor.text.delete('1.0', 'end')
    editor.text.insert('1.0', '#include <stdio.h>\nint main(void) { FILE *f = fopen("check.txt","w"); '
                       'if (!f) return 1; fprintf(f, "%d", 42); return fclose(f); }')
    root.update()
    with patch('studio_desktop.messagebox.askyesno', return_value=False):
        app.allow_files.set(True)
        app.confirm_files()
        assert not app.allow_files.get()
    app.allow_files.set(True)
    run('run')
    assert (desktop.parent/'check.txt').read_text() == '42', app.session.build
    app.load(desktop)
    assert not app.allow_files.get()
    editor = app.editors[0]
    editor.text.delete('1.0', 'end')
    editor.text.insert('1.0', (SDK/'examples/desktop/input.c').read_text())
    root.update()
    app.live_mode.set(True)
    app.start('run')
    wait(lambda: app.live)
    app.entry.insert(0, 'R')
    app.command(None)
    wait(lambda: not app.job)
    assert app.views['Console'].get('1.0', 'end-1c') == 'R'
    app.live_mode.set(False)
    app.stdin.insert('1.0', 'Q')
    run('run')
    assert app.session.console == 'Q', app.session.build
    editor.points.add(4)
    app.start('debug')
    wait(lambda: app.ready and not app.pending)
    command('c')
    assert any('value = 81' in line for line in app.locals), app.locals
    command('c')
    app.send('q')
    wait(lambda: not app.job)
    assert app.views['Console'].get('1.0', 'end-1c') == 'Q'
    settings = Settings(app)
    settings.limits['output'].insert(0, 'out/sample')
    settings.limits['frames'].insert(0, '128')
    settings.inputs['defines'].insert('1.0', 'SAMPLE=7')
    settings.mode.set('Release')
    settings.inputs['includes'].insert('1.0', '.')
    settings.apply()
    root.update()
    assert app.buttons['Debug'].instate(['!disabled'])
    run('build')
    image = app.session.artifact
    assert image.name == 'sample.cvm' and '-DSAMPLE=7' in app.session.plan.flags
    run('clean')
    assert not image.exists()
    run('rebuild')
    assert app.session.artifact.is_file() and not app.session.artifact.with_suffix('.cvmd').exists()
    run('run')
    assert app.session.console == 'Q', app.session.build
    app.board.set('Pico 2 (Simulator)')
    app.configure()
    app.load(desktop)
    assert app.mode.get() == 'Release' and app.board.get() == 'Pico 2 (Simulator)'
    app.mode.set('Debug')
    app.configure()
    app.load(base/'counter/project.json')
    root.update()
    assert app.theme == app.base_theme
    app.cycle(1)
    root.update()
    tree = app.explorer.tree
    assert tree.winfo_ismapped() and not app.files.winfo_ismapped()
    assert app.tabs.index('current') == 1 and tree.selection() == ('file1',)
    assert tree.parent('file2') == 'headers'
    tree.selection_set('file2')
    root.update()
    assert app.tabs.index('current') == 2
    app.close_files()
    root.update()
    assert len(app.editors) == 2 and len(app.rows) == 3
    tree.selection_set('file2')
    root.update()
    assert len(app.editors) == 3
    helper = app.session.path.parent/'extra.h'
    app.session.change_file('create', helper)
    app.refresh_files()
    root.update()
    assert app.tabs.index('current') == 3
    app.session.change_file('remove', helper)
    app.refresh_files()
    root.update()
    assert len(app.editors) == 4 and helper.exists()
    assert tree.parent('file3') == 'other'
    assert app.editors[3].buf not in app.session.buffers
    app.editors[1].points = {4}
    app.editors[1].text.mark_set('insert','5.1')
    app.tabs.select(1)
    workspace.remember(app)
    assert workspace.recent_projects(workspace.read_state(window_file))[0] == app.session.path
    app.load(desktop)
    app.load(base/'counter/project.json')
    assert app.editors[1].points == {4}
    assert app.editors[1].text.index('insert') == '5.1'
    prefs = workspace.Preferences(app)
    prefs.values['indent'].set(4)
    prefs.save()
    assert workspace.preferences()['indent'] == 4
    import studio_editing as editing
    editing.transform(app,'comment')
    root.update()
    assert '/*' in app.editors[1].buf.text
    editing.transform(app,'comment')
    search = editing.Search(app)
    search.query.set('ticks')
    search.scan()
    assert len(search.matches) >= 3
    search.destroy()
    editing.transform(app,'CRLF')
    app.save()
    assert b'\r\n' in app.editors[1].buf.path.read_bytes()
    app.editors[1].text.insert('end','xyz')
    root.update()
    editing.checkpoint(app)
    assert editing.recovery_file(app.editors[1]).exists()
    editing.discard(app)
    menu = root.nametowidget(root['menu'])
    assert [menu.entrycget(i, 'label') for i in range(menu.index('end')+1)] == [
        'File', 'Edit', 'View', 'Project', 'Build', 'Debug', 'Developer Tools', 'Help']
    file_menu = app.menus['File']
    if sys.platform != 'darwin':
        assert file_menu.type(file_menu.index('Preferences…')-1) == 'separator'
        assert file_menu.type(file_menu.index('Quit')-1) == 'separator'
    for menu in app.menus.values():
        root.tk.call(menu.cget('postcommand'))
    assert app.menus['Project'].entrycget('Close project', 'state') == 'normal'
    app.menus['Debug'].invoke('Toggle breakpoint')
    assert app.editors[1].points
    app.menus['Debug'].invoke('Clear all breakpoints')
    assert app.can_undo_clear()
    app.undo_clear()
    assert app.editors[1].points and not app.can_undo_clear()
    app.breakpoints(True)
    assert not any(e.points for e in app.editors)
    app.menus['View'].invoke('Toolbar')
    app.menus['View'].invoke('Output panel')
    assert not app.visible(app.tools) and not app.visible(app.lower)
    app.menus['View'].invoke('Reset window layout')
    assert app.visible(app.tools) and app.visible(app.lower)
    initial = app.mono.cget('size')
    app.menus['View'].invoke('Zoom in')
    assert app.mono.cget('size') == initial + 1
    app.menus['View'].invoke('Reset zoom')
    assert app.mono.cget('size') == initial
    # Exercise widget/class binding order, including cancelled dialogs.
    t = app.editors[1].text
    t.focus_force()
    t.mark_set('insert', '2.3')
    root.update()
    before = t.get('1.0', 'end')
    mod = 'Command' if sys.platform == 'darwin' else 'Control'
    t.event_generate('<%s-a>' % mod)
    root.update()
    assert t.index('sel.first') == '1.0' and t.compare('sel.last', '>=', 'end-1c')
    t.tag_remove('sel', '1.0', 'end')
    with patch('studio_desktop.filedialog.askopenfilename', return_value='') as opened, \
         patch('studio_editing.Search') as searched:
        for key in ('o', 'h'):
            t.event_generate('<%s-%s>' % (mod, key))
            root.update()
            assert t.get('1.0', 'end') == before
        opened.assert_called_once()
        searched.assert_called_once()
    # Exercise the actual Return and closing-brace bindings before highlighting.
    for prefix in ('', '    ', '\t'):
        t.delete('1.0', 'end')
        opening = prefix + 'if (ready) {'
        t.insert('insert', opening)
        t.event_generate('<Return>')
        indented = t.get('1.0', 'end-1c')
        assert indented == opening + '\n' + prefix + app.editors[1].unit
        t.event_generate('<braceright>')
        assert t.get('1.0', 'end-1c') == opening + '\n' + prefix + '}'
        assert t.compare('insert', '==', 'end-1c')
        t.edit_undo()
        assert t.get('1.0', 'end-1c') == indented
    for source, expected in [
        ('{\n  if (ok) {\n    puts("}"); /* { */\n    ', '  }'),
        ('{\n\t\t', '}'),
        ('{\n  /*\n    ', '    }'),
        ('{\n    int a[] = {1', '    int a[] = {1}'),
        ('  {\n  ', '  }'),
    ]:
        t.delete('1.0', 'end')
        t.insert('insert', source)
        t.event_generate('<braceright>')
        assert t.get('insert linestart', 'insert') == expected, source
    for reserved in ('F1', 'F12'):
        workspace.save_json(workspace.user_directory()/'preferences.json',
                            dict(keys=dict(workspace.KEYS, Run=reserved)))
        assert workspace.preferences()['keys'] == workspace.KEYS
    with patch("studio_desktop.messagebox.askyesnocancel", return_value=False):
        app.load(desktop)
    root.update()
    e = app.editors[0]
    e.text.insert('1.0', '/* first */\n')
    root.update()
    editing.checkpoint(app)
    recovery = editing.recovery_file(e)
    old = recovery.read_bytes()
    e.text.insert('1.0', '/* second */\n')
    root.update()
    run('run')
    assert not recovery.exists()
    recovery.write_bytes(old)
    with patch('studio_editing.messagebox.showwarning') as warned:
        editing.recover(app)
        warned.assert_called_once()
    assert not recovery.exists() and e.buf.text.startswith('/* second */')
    assert any(recovery.parent.glob('conflict-*'))
    e.buf.path.write_bytes(e.buf.original + b'\n')
    with patch('studio_desktop.messagebox.showerror'):
        assert not app.save()
    editing.reload_file(app)
    root.update()
    assert e.buf.original == e.buf.path.read_bytes()
    import json
    project = create('desktop', base/'multiple units')
    data = json.loads(project.read_text())
    names = ['left/part.c', 'right/part.c', 'two words.c']
    data['build']['sources'] = names
    project.write_text(json.dumps(data))
    for i, name in enumerate(names):
        source = project.parent/name
        source.parent.mkdir(exist_ok=True)
        source.write_text('int f%d(void) {\n return %d;  \n}\n' % (i, i))
    (project.parent/'main.c').write_text(
        'int f0(void); int f1(void); int f2(void);\n'
        'int main(void) {\n return f0()+f1()+f2();\n}\n')
    app.load(project)
    root.update()
    for editor in app.editors[1:]:
        editor.points = {2, 4}
        editor.anchor_points()
        app.tabs.select(editor.frame)
        editing.transform(app, 'trim')
        root.update()
        assert editor.points == {2, 4}
    app.start('debug')
    wait(lambda: app.ready and not app.pending)
    points = app.inspector.points
    tree = points.tree
    assert len(points.rows) == len(tree.get_children()) == 6
    tree.selection_set(tree.get_children()[3])
    root.update()
    assert 'No executable code on this line' in points.detail['text']
    assert str(project.parent) not in points.detail['text']
    height = tree.winfo_height()
    record = points.selected()
    with patch.object(app, 'diagnostic_name', return_value='folder/' * 100):
        points.describe()
        root.update()
        assert tree.winfo_height() == height
    if points.detail.winfo_viewable():
        assert root.winfo_containing(points.detail.winfo_rootx()+5, points.detail.winfo_rooty()+5) == points.detail
    with patch('studio_debug.messagebox.showinfo') as info:
        points.show_details()
        assert str(record[0]) in info.call_args[0][1]
    points.describe()
    assert app.status.get().startswith('Paused'), app.status.get()
    with patch.object(app, 'send') as send:
        points.toggle()
        send.assert_not_called()
    assert all(e.states == {2:'enabled', 4:'rejected'} for e in app.editors[1:])
    app.tabs.select(app.editors[1].frame)
    root.update()
    editor = app.editors[1]
    y = editor.text.dlineinfo('4.0')[1] + 2
    editor.gutter.event_generate('<Motion>', x=9, y=y)
    assert 'No executable code' in editor.tip_label['text']
    editor.gutter.event_generate('<Leave>')
    assert editor.tip is None
    paused_status = app.status.get()
    with patch.object(app, 'send') as send:
        editor.gutter.event_generate('<Button-1>', x=9, y=y)
        assert editor.points == {2} and not editor.inactive
        editor.gutter.event_generate('<Button-1>', x=9, y=y)
        assert 'Choose a line containing a statement' in editor.tip_label['text']
        editor.text.mark_set('insert', '4.0')
        with patch.dict(app.job.sites, {(editor.buf.path, 4): {'a': '1', 'b': '2'}}):
            app.inspector.location('until')
            assert 'Multiple code locations' in editor.tip_label['text']
        editor.hide_hint()
        assert len(points.rows) == len(tree.get_children()) == 5
        tree.selection_set(tree.get_children()[3])
        root.update()
        assert points.actions['Enable'].instate(['disabled'])
        points.actions['Remove'].invoke()
        assert len(points.rows) == len(tree.get_children()) == 4
        assert app.status.get() == paused_status
        send.assert_not_called()
    editor.text.mark_set('insert', '2.0')
    app.inspector.location('until')
    wait(lambda: app.ready)
    assert app.session.active == 1
    command('disable 1')
    assert app.editors[1].states[2] == 'disabled'
    tree.selection_set(tree.get_children()[0])
    root.update()
    assert points.actions['Enable']['text'] == 'Enable'
    points.actions['Go to source'].invoke()
    points.actions['Enable'].invoke()
    wait(lambda: app.ready)
    assert app.editors[1].states[2] == 'enabled'
    assert not app.editors[1].buf.disabled_points
    command('disable 1')
    app.stop()
    wait(lambda: not app.job)
    editor.text.insert('1.0', '/* heading */\n')
    root.update()
    assert editor.buf.disabled_points == {3}
    assert app.save()
    app.close_project()
    app.load(project)
    root.update()
    assert app.editors[1].buf.disabled_points == {3}
    app.start('debug')
    wait(lambda: app.ready and not app.pending)
    assert app.editors[1].states[3] == 'disabled'
    points.actions['Remove all'].invoke()
    wait(lambda: app.ready and not app.pending)
    assert not app.active_points and not points.rows and not any(b.points for b in app.point_buffers())
    assert points.actions['Remove all'].instate(['disabled'])
    assert app.can_undo_clear() and points.undo.winfo_manager()
    points.undo.invoke()
    wait(lambda: app.ready and not app.pending)
    assert app.editors[1].states[3] == 'disabled'
    assert len(app.active_points) == 3 and len(points.rows) == 4
    assert not app.can_undo_clear()
    app.breakpoints(True)
    wait(lambda: app.ready and not app.pending)
    app.stop()
    wait(lambda: not app.job)
    abandoned = base/'cancelled'
    app.editors[0].text.insert('1.0', '/* unsaved */')
    root.update()
    with patch('studio_workspace.Path.home', return_value=base), \
         patch('studio_desktop.filedialog.asksaveasfilename', return_value=str(abandoned)), \
         patch('studio_desktop.messagebox.askyesnocancel', return_value=None):
        app.new('desktop')
    assert not abandoned.exists(), abandoned
    # Windows temporary paths may use short names, macOS resolves /var.
    assert app.session.path.samefile(project), (app.session.path, project)
    app.paths.append(abandoned)
    with patch('studio_desktop.messagebox.askyesno', return_value=True):
        app.open_recent(abandoned)
    assert abandoned not in workspace.recent_projects(workspace.read_state(window_file))
    prefs = workspace.Preferences(app)
    settings_file = base/'portable.json'
    with patch('studio_workspace.filedialog.asksaveasfilename', return_value=str(settings_file)):
        prefs.export_file()
    prefs.values['indent'].set('8')
    with patch('studio_workspace.filedialog.askopenfilename', return_value=str(settings_file)):
        prefs.import_file()
        assert prefs.collect() == app.prefs
        settings_file.write_text('{}')
        with patch('studio_workspace.messagebox.showerror') as error:
            prefs.import_file()
            error.assert_called_once()
    prefs.destroy()
    app.find()
    bar = app.findbar
    bar.entry.delete(0, 'end')
    bar.entry.insert(0, 'RETURN')
    bar.count()
    assert bar.total.get() == '0 matches'
    bar.case.set(False)
    bar.next()
    assert bar.total.get() == '1 matches'
    assert 'Selected 6' in app.location.get()
    bar.previous()
    bar.close()
    t = app.editors[0].text
    t.insert('1.0', 'int = ;\n')
    root.update()
    run('build')
    assert app.logs.select() == str(app.problems)
    assert app.problem_tree.get_children() and 'Build time' in app.session.build
    root.geometry('850x560')
    root.update()
    assert not app.values.winfo_viewable()
    app.toggle_panel(app.side)
    workspace.remember(app)
    app.toggle_panel(app.side)
    workspace.restore(app)
    root.update()
    assert str(app.side) not in app.layout.panes()
    import studio_help
    report = studio_help.diagnostic_report(app)
    assert VERSION in report and 'Target vm' in report
    assert str(base) not in report and 'int = ;' not in report
    root.destroy()

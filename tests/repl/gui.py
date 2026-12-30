"""Drive the real Interactive tab under an isolated Tk profile."""
import os
from pathlib import Path
import sys
import tempfile
import time
import tkinter as tk
from unittest.mock import patch

home = tempfile.TemporaryDirectory()
os.environ.update(HOME=home.name, XDG_CONFIG_HOME=home.name)
sys.path.insert(0, sys.argv[1])
from studio_desktop import Desktop

root = tk.Tk()
app = Desktop(root)
panel = app.interactive
root.update()
view = app.menus['View']
app.refresh_menu('View', view)
assert view.entrycget('Output', 'state') == 'normal'
output = view.nametowidget(view.entrycget('Output', 'menu'))
assert output.entrycget('Console', 'state') == 'disabled'
assert output.entrycget('Interactive', 'state') == 'normal'
output.invoke('Interactive')
root.update()
assert app.logs.select() == str(panel)
assert app.visible(app.lower)
assert panel.expanded is not None and not app.editor_header.winfo_manager()
panel.expand_button.invoke()
root.update()
assert app.welcome.winfo_manager() and panel.expanded is None
assert not app.editors and app.session is None
panel.open()
root.update()
assert panel.standalone and panel.expand_button.cget('text') == 'Welcome'
panel.inspector.show()
root.update()
panel.fit_toolbar(502)
panel.fill_more()
assert panel.more.winfo_manager() and panel.send.winfo_manager()
assert not panel.inspector.frame.winfo_manager()
assert panel.inspector.local_button in panel.hidden
panel.fit_toolbar(1400)
assert panel.inspector.frame.winfo_manager() and not panel.hidden
panel.inspector.toggle_variables()
panel.inspector.locals.set('\n'.join(f'reading{i} = {i}' for i in range(15)))
root.update()
split = panel.inspector.panes
assert len(split.panes()) == 3
split.sash_place(0, 0, 1)
root.update()
assert panel.inspector.source.winfo_height() >= 90 and panel.inspector.lines.winfo_viewable()
panel.inspector.remember_sizes()
assert len(app.history['prompt_split_slv']) == 2
panel.inspector.toggle_variables()
panel.inspector.show(False, False)
panel.fit_toolbar()
app.refresh_menu('View', view)
assert output.entrycget('Console', 'state') == 'disabled'


def choose(index, value, confirm=None):
    box = panel.selectors[index]
    assert box.instate(['readonly', '!disabled'])
    with patch('studio_interactive.messagebox.askyesnocancel',
               return_value=False if confirm else None) as ask:
        box.current(box['values'].index(value))
        box.event_generate('<<ComboboxSelected>>')
        root.update()
        assert ask.call_count == int(confirm is not None)



def settle():
    deadline = time.monotonic() + 10
    while panel.busy:
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline
    root.update()

def enter(text):
    panel.input.insert('1.0', text)
    panel.send.invoke()
    if text != ':help':
        assert all(box.instate(['disabled']) for box in panel.selectors)
    deadline = time.monotonic() + 10
    while panel.busy:
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline
    return panel.output.get('1.0', 'end').strip()


panel.input.insert('1.0', 'PRINT 42')
choose(0, 'C', False)
assert panel.input.get('1.0', 'end-1c') == 'PRINT 42'
switch_file = Path(home.name)/'switch.cvmrepl'
with patch('tkinter.messagebox.askyesnocancel', return_value=True), \
        patch('tkinter.filedialog.asksaveasfilename', return_value=str(switch_file)):
    panel.language.set('C')
    panel.change_selection(None)
assert panel.session_paths['BASIC', 'Desktop VM'] == str(switch_file)
assert '"language": "BASIC"' in switch_file.read_text()
assert not panel.input.get('1.0', 'end-1c')
choose(0, 'BASIC')
choose(1, 'Pico 2 (Hardware)')
from studio_monitor_client import board_summary
info = board_summary('CVM 0.1.8 pico2 Cortex-M33 DBG1 CELL1', 'COM3')
assert all(key in info for key in ('Cortex-M33', 'Compatible', '0.1.8', 'RAM only', 'COM3'))
assert 'Update monitor UF2' in board_summary('CVM 0.1.9 pico2 DBG1', 'COM3')
assert 'unknown' in board_summary('', 'COM3')
assert 'Local variables and parameters: available' in info and 'monitor update required' in info
assert 'Paused global variables: available' in board_summary('CVM 1 pico2 DBG1 CELL1 GWORD1', 'COM3')
assert 'Interactive execution: unavailable' in board_summary('CVM 1 DBG1', 'COM3')
with patch('studio_help.manual') as manual:
    panel.nametowidget(panel.file_button.cget('menu')).invoke('Pico 2 firmware instructions…')
    manual.assert_called_once_with(app, 'repl', 'physical-pico-2')
with patch('studio_monitor.connect') as setup:
    panel.setup.invoke()
    setup.assert_called_once_with(app)
with patch('studio_monitor.execution_port') as usb:
    assert ':board' in enter(':help') and not usb.called
    for query, expected in [(':vars', 'No declarations'), (':history', 'No submissions'),
                            (':details', 'No runtime fault'), (':typo', 'Unknown command')]:
        panel.input.insert('1.0', query)
        panel.send.invoke()
        assert expected in panel.output.get('end-3l', 'end') and not usb.called
    assert panel.device.cget('text') == 'Disconnected'
    panel.input.insert('1.0', ':debug')
    panel.send.invoke()
    assert panel.offline_debug and not usb.called
    panel.inspector.buttons[':debug'].invoke()
    assert not panel.offline_debug and not usb.called
    panel.inspector.buttons[':debug'].invoke()
    panel.input.insert('1.0', ':debug cancel')
    panel.send.invoke()
    assert not panel.offline_debug and not usb.called
assert panel.session is None
panel.input.insert('1.0', ':his')
assert panel.complete_command() == 'break'
assert panel.input.get('1.0','end-1c') == ':history'
panel.input.delete('1.0','end')
with patch('tkinter.simpledialog.askstring', return_value='foo'):
    panel.search_history()
assert panel.session is None and 'No submissions yet.' in panel.output.get('1.0','end')
choose(1, 'Desktop VM')
assert enter(':vars').endswith('No declarations yet.')
assert enter('DIM saved = 21')
panel.inspector.variable_button.invoke()
settle()
table = panel.inspector.variables
root.update()
assert root.winfo_containing(table.winfo_rootx() + 8, table.winfo_rooty() + 8) == table
assert table.get_children() and table.set(table.get_children()[0], 'Value') == '21'
assert panel.session.journal.cells == ['DIM saved = 21']
hint = panel.inspector.firmware
assert not hint.winfo_manager()
with patch.object(panel.session, 'port', 'COM3'), patch.object(panel.session, 'retained_words', False):
    panel.inspector.explain_values(panel.session)
    assert hint.winfo_manager() and 'GVALUE1' in hint.cget('text')
    with patch('studio_help.manual') as guide:
        hint.invoke()
        guide.assert_called_once_with(app, 'repl', 'physical-pico-2')
    with patch.object(panel.session, 'paused', True):
        panel.inspector.explain_values(panel.session)
        assert not hint.winfo_manager()
        with patch.object(panel.session, 'global_words', False):
            panel.inspector.explain_values(panel.session)
            assert 'GWORD1' in hint.cget('text')
panel.inspector.explain_values(None)
assert not hint.winfo_manager()
table.selection_set(table.get_children()[0])
for field, expected in [('name', 'saved'), ('type', 'INTEGER'), ('value', '21')]:
    panel.inspector.variable_menu.invoke('Copy '+field)
    assert table.clipboard_get() == expected
table.column('Name', width=400)
root.update()
assert table.xview()[1] < 1
table.column('Name', width=108)
panel.inspector.show_tip('long_variable_identifier', 20, 20)
assert panel.inspector.tip.winfo_exists()
panel.inspector.hide_tip()
panel.inspector.variable_button.invoke()
assert enter('PRINT saved*2').endswith('42')
assert enter(':history DIM').endswith('1  DIM saved = 21')
assert enter(':history zzzz').endswith('No matching submissions.')
first = panel.session
panel.input.insert('1.0', 'PRINT 98')
panel.recall(-1)
panel.recall(1)
assert panel.input.get('1.0', 'end-1c') == 'PRINT 98'
panel.input.insert('end', '\nPRINT 99')
assert panel.navigate(-1) is None
panel.recall(-1)
panel.recall(1)
assert panel.input.get('1.0', 'end-1c') == 'PRINT 98\nPRINT 99'
panel.input.delete('1.0', 'end')
enter('FUNCTION pending(n)')
assert ':cancel' in panel.prompt.get()
enter(':help')
assert panel.session.journal.draft == ['FUNCTION pending(n)']
enter(':cancel')
assert not panel.session.journal.draft
assert enter("PRINT saved*2").endswith("42")
choose(0, 'BASIC')
choose(0, 'C', False)
choose(1, 'Pico 2 (Simulator)', False)
assert panel.language.get() == 'BASIC' and panel.target.get() == 'Desktop VM'
assert panel.session is first and enter('PRINT saved*2').endswith('42')
panel.recall(-1)
assert panel.input.get('1.0', 'end-1c') == 'PRINT saved*2'
choose(1, 'Pico 2 (Simulator)', True)
assert first.peer.closed and panel.session is None and not panel.history
assert not panel.input.get('1.0', 'end-1c')
assert 'Error:' in enter('PRINT (')
assert panel.output.tag_cget('error', 'background') == app.theme['error_line']
start, end = panel.output.tag_ranges('error')
assert panel.output.get(start, end).startswith('Error: expected identifier')
assert 'GP25 LOW' in panel.device.cget('text')
enter('GPIO_TOGGLE LED_GREEN')
assert 'GP25 HIGH' in panel.device.cget('text')
failed = panel.session
choose(0, 'C', True)
assert failed.peer.closed and panel.session is None and panel.index == 0
assert panel.target.get() == 'Pico 2 (Simulator)'
assert enter('21*2').endswith('42')
assert 'GP25 LOW' in enter(':board')
enter(':load ' + str(Path(__file__).with_name('diagnostic.c')))
start, end = panel.output.tag_ranges('error')[-2:]
marked = panel.output.get(start, end)
assert marked.startswith('Error: ') and "Unknown identifier 'print'" in marked
assert '^^^^^' in marked and panel.output.get('1.0', start).endswith('0\n')
assert 'Rejected ' in enter(':pending')
assert panel.snapshot()[-1][str(len(panel.session.journal.cells))][0][1] == 'rejected'
assert not panel.can_export()
enter(':discard')
end = panel.output.tag_ranges('error')[-1]
enter('printf("Hello");')
assert "Hello\n>>> 42" in enter("42")
assert enter('puts("Error: ordinary output");').endswith('Error: ordinary output')
assert panel.output.tag_ranges('error')[-1] == end
assert 'Debug next' in enter(':debug')
assert 'still armed' in enter('int value_for_debug = 7;')
assert 'still armed' in enter('int helper(void) { return 42; }')
assert panel.inspector.buttons[':debug'].cget('text') == 'Cancel debug'
assert 'cancelled' in enter(':debug cancel') and not panel.session.pause_next
enter(':debug')
assert 'Paused at' in enter('6*7')
assert enter(':history').endswith('[paused]')
assert enter(':continue').endswith('42')
with patch('studio_interactive.messagebox.askyesno', return_value=True):
    panel.reset_button.invoke()
assert panel.session is None
choose(1, 'Desktop VM')
with patch('studio_interactive.Session', side_effect=OSError('connection failed')):
    assert 'connection failed' in enter('42')
choose(1, 'Pico 2 (Simulator)')
assert enter('21*2').endswith('42')
assert not app.editors
panel.input.insert('1.0', 'int not_sent = 9;')
with patch('tkinter.messagebox.askyesnocancel', return_value=None):
    app.close()
    assert panel.winfo_exists() and not panel.session.peer.closed
with patch('tkinter.messagebox.askyesnocancel', return_value=False):
    assert panel.confirm_exit()
with patch('tkinter.messagebox.askyesnocancel', return_value=True), \
        patch('tkinter.filedialog.asksaveasfilename', return_value=''):
    assert not panel.confirm_exit()
saved = Path(home.name)/'new.cvmrepl'
with patch('tkinter.messagebox.askyesnocancel', return_value=True), \
        patch('tkinter.filedialog.asksaveasfilename', return_value=str(saved)):
    assert panel.confirm_exit()
import json
record = json.loads(saved.read_text())
assert record['input'] == 'int not_sent = 9;' and record['cells'] == ['21*2']
with patch('tkinter.messagebox.askyesnocancel') as prompt:
    assert panel.confirm_exit() and not prompt.called
def reopen(path, consent):
    with patch('tkinter.filedialog.askopenfilename', return_value=str(path)), \
            patch('tkinter.messagebox.askyesno', return_value=consent), \
            patch('tkinter.messagebox.askyesnocancel', return_value=False):
        panel.open_session()
        deadline = time.monotonic()+10
        while panel.busy:
            root.update()
            time.sleep(.01)
            assert time.monotonic() < deadline

before = panel.session
reopen(saved, False)
assert panel.session is before
reopen(saved, True)
assert before.peer.closed and panel.snapshot() == panel.saved
assert panel.input.get('1.0', 'end-1c') == 'int not_sent = 9;'
panel.input.delete('1.0', 'end')
choose(0, 'BASIC', True)
enter('DIM q = 42')
enter('FUNCTION f(n)')
with patch('tkinter.filedialog.asksaveasfilename', return_value=str(saved)):
    assert panel.save_session()
enter(':cancel')
reopen(saved, True)
assert panel.session.journal.draft == ['FUNCTION f(n)']
enter(':cancel')
assert enter('q').endswith('42')
for transcript in (True, False):
    dest = Path(home.name)/('log.txt' if transcript else 'program.bas')
    with patch('tkinter.filedialog.asksaveasfilename', return_value=str(dest)):
        panel.save_copy(transcript)
    assert ('>>> q' if transcript else 'SUB main') in dest.read_text()
original = saved.read_text()
# Review only includes unsubmitted rows. It preserves edits and explicit exclusions.
from studio_repl_review import Review
def include_tail():
    dialog = root.grab_current()
    if dialog is None:
        root.after(10, include_tail)
        return
    dialog.editor.insert('end', '_edited')
    dialog.include.invoke()
    dialog.ok()

rows = [('6*7', ''), ('typo', 'rejected'), ('1/0', 'unfinished or faulted'),
        ('123', 'skipped'), ('42', 'unsubmitted')]
root.after(30, include_tail)
review = Review(panel, rows)
assert review.result == [rows[0], ('typo_edited', 'rejected'), *rows[2:4], ('42', '')]
assert '2 active · 1 rejected · 0 unsubmitted' in review.summary.get()
original_session = panel.session
with patch.object(panel.target, 'get', return_value='Pico 2 (Hardware)'), \
        patch.object(panel, 'hardware_port', return_value='COM9'), \
        patch('tkinter.messagebox.askyesno', return_value=False) as confirm:
    panel.replay(saved, dict(cells=['42'], language='C'))
    assert confirm.call_args.args[0] == 'Replay on hardware?'
    assert 'COM9' in confirm.call_args.args[1] and confirm.call_args.kwargs['default'] == 'no'
    assert panel.session is original_session

# Legacy replay stops without losing later source or the draft.
for language in ("BASIC", "C"):
    saved.write_text(json.dumps(dict(format="CVMREPL1", language=language, cells=["6*7", "1/0", "100+23"], draft=[], input="")))
    reopen(saved, True)
    assert panel.session.faults == {2} and panel.session.held == {"2": [["100+23", "unsubmitted"]]}
    assert not panel.can_export()
    assert panel.review_saved.winfo_manager()
    assert 'only continues a live file' in enter(':resume')
    with patch('studio_interactive.Review') as inactive:
        inactive.return_value.result = None
        panel.review_saved.invoke()
        assert inactive.call_args.args[1][-1] == ('100+23', 'unsubmitted')
    with patch("tkinter.filedialog.asksaveasfilename", return_value=str(saved)):
        assert panel.save_session()
    with patch("studio_interactive.Review") as review:
        review.return_value.result = [("6*7", ""), ("1/0", "skipped"), ("100+23", "")]
        reopen(saved, True)
        assert review.call_args.args[1][1][1] == "unfinished or faulted"
    assert panel.session.journal.cells == ["6*7", "100+23"] and not panel.session.faults

# A reviewed file remains clean until the source or replay choices change.
for language in ('C', 'BASIC'):
    details = dict(original='1/0', diagnostic='Unknown identifier')
    saved.write_text(json.dumps(dict(format='CVMREPL3', language=language, cells=['6*7'],
                                     draft=[], input='', held={'1': [['bad', details], ['9', 'unsubmitted']]})))
    with patch('studio_interactive.Review') as dialog:
        dialog.return_value.result = [('6*7', ''), ('bad', details), ('9', 'unsubmitted')]
        reopen(saved, True)
        with patch('tkinter.messagebox.askyesnocancel') as prompt:
            assert panel.confirm_exit('switching targets') and not prompt.called
        dialog.return_value.result = [('6*7', ''), ('changed', details), ('9', '')]
        reopen(saved, True)
        with patch('tkinter.messagebox.askyesnocancel', return_value=None) as prompt:
            assert not panel.confirm_exit('switching targets') and prompt.called

saved.write_text(original)
reopen(saved, True)
enter(":cancel")
enter("q")
saved.write_text('{"format":"CVMREPL1","language":"C","cells":[":reset"],"draft":[],"input":""}')
before = panel.session
with patch('tkinter.messagebox.showerror') as error:
    reopen(saved, True)
    assert error.called and panel.session is before
inspect = panel.inspector
enter('FUNCTION twice(n)\nRETURN n*2\nEND FUNCTION')
inspect.toggle.invoke()
root.update()
inspect.function_button.invoke()
assert 'FUNCTION twice(n)' in inspect.functions.get('1.0', 'end')
inspect.function_button.invoke()
inspect.variable_button.invoke()
settle()
assert all(table.set(item, 'Name') != 'twice' for item in table.get_children())
inspect.variable_button.invoke()
site = inspect.sites.index((3, 2))
inspect.lines.selection_set(site)
inspect.lines.event_generate('<ButtonRelease-1>')
settle()
assert panel.session.breakpoints == {(3, 2)}
assert 'Paused at 3:2' in enter('twice(21)')
assert 'n = 21' in inspect.locals.get()
assert 'Paused' in panel.prompt.get() and inspect.lines.curselection() == (site,)
assert enter('N * 2').endswith('42')
assert enter('n = 7').endswith('0')
assert enter('n = 21').endswith('1')
assert enter(':hex n').endswith('0x00000015')
assert enter('n + 2147483647').endswith('-2147483628')
assert 'read-only' in enter('n()')
assert panel.input.get('1.0', 'end-1c') == 'n()'
panel.input.delete('1.0', 'end')
assert enter('n').endswith('21')
panel.input.insert('1.0', 'q')
inspect.buttons[':continue'].invoke()
settle()
assert panel.input.get('1.0', 'end-1c') == 'q'
assert panel.output.get('1.0','end').strip().endswith('42')
panel.input.delete('1.0', 'end')
enter(':break 3:1')
assert len(panel.session.breakpoints) == 2
assert 'Paused at 3:1' in enter('twice(7)')
assert 'Paused at 3:2' in enter(':continue')
enter(':break')
assert not panel.session.breakpoints
enter(':out')
if panel.session.paused:
    enter(':continue')
inspect.buttons[':debug'].invoke()
settle()
assert 'still armed' in enter('DIM unused = 12')
settle()
enter('twice(21)')
for i in range(2):
    inspect.buttons[':step'].invoke()
    settle()
assert 'n = 21' in inspect.locals.get()
inspect.buttons[':next'].invoke()
settle()
if panel.session.paused:
    inspect.buttons[':continue'].invoke()
    settle()
assert not panel.session.paused
with patch('studio_help.manual') as help_page:
    panel.help_button.invoke()
    help_page.assert_called_once_with(app, 'repl', 'first-session')

def example(label):
    panel.example_menu()
    before = len(panel.history)
    panel.example_choices.invoke(label)
    assert len(panel.history) == before and not panel.busy
    panel.send.invoke()
    settle()
    return panel.output.get('1.0', 'end').strip()

choose(1, "Desktop VM", True)
enter("42")
for lang in ('C', 'BASIC'):
    choose(0, lang, True)
    assert 'LED · toggle' not in dict(panel.examples())
    assert example('Arithmetic').endswith('42')
    example('Variable · define')
    assert example('Variable · use').endswith('42')
    example('Function · define')
    example('Debug · pause on next input')
    assert 'Paused at' in example('Function · call')
    assert 'Paused' in enter(':until 4:2')
    assert enter('n + 1').endswith('22')
    assert enter(':continue').endswith('42')
    choose(1, 'Pico 2 (Simulator)', True)
    if lang == 'C':
        example('LED · include board header first')
    example('LED · toggle')
    assert example('LED · read').endswith('1')
    assert 'GP25 HIGH' in example('Board information')
    choose(1, 'Desktop VM', True)
    enter('42')
choose(1, 'Pico 2 (Hardware)', True)
with patch('studio_monitor.execution_port') as usb:
    panel.example_menu()
    panel.example_choices.invoke('LED · toggle')
    assert not usb.called and not panel.session
    with patch('tkinter.messagebox.askyesno', return_value=False):
        panel.example_choices.invoke('Arithmetic')
        assert panel.input.get('1.0','end-1c') == 'GPIO_TOGGLE LED_GREEN'
panel.input.delete('1.0','end')
choose(1, 'Desktop VM')
enter('42')
from studio_repl import paste_cells, SessionError
assert paste_cells("C", "int sum =\n20+22;\nsum") == ["int sum =\n20+22;", "sum"]
assert len(paste_cells('C', 'int f(int n)\n{\nreturn n;\n}\nf(42)')) == 2
assert len(paste_cells('BASIC', 'FUNCTION f(n)\nRETURN n\nEND FUNCTION\nf(42)')) == 2
for bad in ('1\n:reset', 'int f(int n) {', '1\n'*101):
    try:
        paste_cells('C', bad)
        assert False
    except SessionError:
        pass
for lang in ('BASIC', 'C'):
    with patch('tkinter.messagebox.askyesno', return_value=True):
        panel.reset()
    if panel.language.get() != lang:
        choose(0, lang)
    pair = '6*7\n100+23'
    function = ('FUNCTION twice(n)\nRETURN n*2\nEND FUNCTION' if lang == 'BASIC'
                else 'int twice(int n) {\nreturn n*2;\n}')
    with patch('studio_interactive.PastePreview') as preview:
        panel.clipboard_clear()
        panel.clipboard_append(function)
        panel.input.event_generate('<<Paste>>')
        root.update()
        assert not preview.called and panel.input.get('1.0','end-1c') == function
        panel.input.delete('1.0','end')
        panel.clipboard_clear()
        panel.clipboard_append(pair)
        preview.return_value.result = None
        panel.input.event_generate('<<Paste>>')
        assert preview.called and not panel.session and not panel.input.get('1.0','end-1c')
        preview.return_value.result = preview.INSERT
        panel.input.event_generate('<<Paste>>')
        assert panel.input.get('1.0','end-1c') == pair
        panel.input.delete('1.0','end')
        preview.return_value.result = pair.splitlines()
        panel.input.event_generate('<<Paste>>')
        settle()
        assert panel.session.journal.cells == pair.splitlines()
    with patch('tkinter.messagebox.askyesno', return_value=True):
        panel.reset()
    header = 'FUNCTION bar(a)' if lang == 'BASIC' else 'int bar(int a)'
    enter(':debug')
    enter(header)
    assert panel.cancel_input.winfo_manager() and ':debug cancel' in panel.prompt.get()
    panel.inspector.buttons[':debug'].invoke()
    settle()
    assert not panel.session.pause_next and panel.session.journal.draft == [header]
    panel.cancel_input.invoke()
    settle()
    assert not panel.session.journal.draft and enter('42').endswith('42')
    enter(':debug')
    enter(header)
    enter(':cancel')
    assert panel.session.pause_next
    enter(':debug cancel')
    with patch('tkinter.messagebox.askyesno', return_value=True):
        panel.reset()
    with patch.object(panel, 'clipboard_get', return_value='6*7\n1/0\n100+23'), patch('studio_interactive.PastePreview') as preview:
        preview.return_value.result = ['6*7', '1/0', '100+23']
        panel.paste_run()
        settle()
        assert 'Faulted' in panel.prompt.get()
        assert '[faulted]' in enter(':history')
        assert panel.snapshot()[4:] == ([2], {'2': [['100+23', 'unsubmitted']]})
        preview.return_value.result = ['1/1', '100+23']
        panel.paste_run(True)
        settle()
        assert panel.snapshot()[1] == ['6*7', '1/1', '100+23']
        assert 'superseded' in enter(':history') and '1/0' not in panel.session.export()
    source = Path(home.name)/'two rows.txt'
    zero = 'int zero = 0;' if lang == 'C' else 'DIM zero = 0'
    init = 'int answer = 42 / zero;' if lang == 'C' else 'DIM answer = 42 / zero'
    source.write_text(zero+'\n'+init+'\nanswer * 2\n')
    assert 'Division by zero' in enter(':load '+str(source))
    with patch('studio_interactive.FileReview') as review:
        review.return_value.result = True
        enter(':retry')
        review.assert_called_once_with(panel, ':retry')
    with patch.object(panel.session, 'port', 'COM3'), patch('studio_interactive.FileReview') as review:
        review.return_value.result = None
        panel.input.insert('1.0', ':retry')
        panel.submit()
        assert not panel.input.get('1.0', 'end-1c') and panel.session.file_fault
        corrected = ':retry '+init.replace('zero', '2')
        panel.file_command(corrected)
        assert panel.input.get('1.0', 'end-1c') == corrected
        assert panel.session.file_fault and not panel.busy
        panel.input.delete('1.0', 'end')
    with patch('tkinter.messagebox.askyesno', return_value=False) as warning:
        panel.file_command(':skip')
        assert warning.called and panel.session.file_fault
    partial = Path(home.name)/'correction.cvmrepl'
    with patch('tkinter.filedialog.asksaveasfilename', return_value=str(partial)):
        assert panel.save_session()
    typo = init.replace('zero', 'misspelled')
    assert 'misspelled' in enter(':retry '+typo)
    with patch('tkinter.messagebox.askyesnocancel', return_value=None) as prompt:
        assert not panel.confirm_exit('switching targets') and prompt.called
    with patch('tkinter.filedialog.asksaveasfilename', return_value=str(partial)):
        assert panel.save_session()
    from studio_repl_files import read_session, review_rows
    raw = read_session(partial)
    rows = review_rows(raw['cells'], raw['faults'], raw['held'])
    text, reason = next(row for row in rows if isinstance(row[1], dict))
    assert text == typo and reason['original'] == init and 'misspelled' in reason['diagnostic']
    def check_draft():
        dialog = root.grab_current()
        assert dialog.editor.get('1.0', 'end-1c') == typo
        dialog.geometry('540x380')
        dialog.update_idletasks()
        actions = dialog.pack_slaves()[0]
        assert all(w.winfo_viewable() for w in actions.winfo_children())
        assert dialog.viewport.yview()[1] < 1
        dialog.viewport.yview_moveto(1)
        assert dialog.viewport.yview()[1] == 1
        dialog.toggle()
        assert dialog.rows[dialog.index] == (typo, '')
        assert dialog.restore.instate(['!disabled'])
        dialog.toggle()
        assert dialog.rows[dialog.index] == (typo, reason)
        assert 'misspelled' in dialog.error.get('1.0', 'end')
        dialog.include_remaining()
        assert dialog.rows[dialog.index][1] == reason
        dialog.restore.invoke()
        assert dialog.editor.get('1.0', 'end-1c') == init
        dialog.cancel()
    root.after(100, check_draft)
    assert Review(panel, rows).result is None
    def decline_repeat():
        dialog = root.grab_current()
        assert dialog.action == ':retry'
        dialog.cancel()
    root.after(100, decline_repeat)
    panel.queue_buttons[':retry'].invoke()
    assert panel.session.file_edit[0] == typo and not panel.busy
    preview = panel.session.pending_source()
    assert typo in preview and preview.endswith('Bare :retry repeats this failed row\n'+init+'\n')
    def edit_initializer():
        dialog = root.grab_current()
        if dialog is None:
            root.after(10, edit_initializer)
            return
        assert dialog.editor.get('1.0', 'end-1c') == typo
        assert 'misspelled' in dialog.diagnostic.get('1.0', 'end-1c')
        dialog.restore()
        assert dialog.editor.get('1.0', 'end-1c') == init
        dialog.editor.delete('1.0', 'end')
        dialog.editor.insert('1.0', init.replace('zero', '2'))
        dialog.ok()
    assert 'zero' in panel.session.file_error.lower()
    root.after(50, edit_initializer)
    panel.queue_buttons['edit'].invoke()
    settle()
    assert enter(':resume').endswith('42')
    recovered = Path(home.name)/'recovered.cvmrepl'
    with patch('tkinter.filedialog.asksaveasfilename', return_value=str(recovered)):
        assert panel.save_session()
    with patch('tkinter.messagebox.askyesno', return_value=True):
        panel.reset()
        panel.open_session(str(recovered))
        settle()
    assert enter('answer * 2').endswith('42')
    source.write_text('7*7\n'+zero+'\nzero\n')
    previous = panel.session
    count = len(previous.journal.cells)
    source.write_text('7*7\n'+zero+'\n'+zero+'\n')
    with patch.object(panel.target, 'get', return_value='Pico 2 (Hardware)'), patch(
            'tkinter.messagebox.askyesno') as usb:
        panel.file_command(':debugfile '+str(source))
        assert not usb.called and not panel.busy and len(previous.journal.cells) == count
        assert 'No rows ran' in panel.output.get('end-4l', 'end')
    source.write_text('7*7\n'+zero+'\nzero\n')
    with patch('studio_interactive.LoadConflict') as conflict:
        conflict.return_value.result = None
        panel.file_command(':load '+str(source))
        assert conflict.call_args.args[1] == ['zero']
        assert len(previous.journal.cells) == count and not panel.busy
        conflict.return_value.result = 'fresh'
        with patch.object(panel.target, 'get', return_value='Pico 2 (Hardware)'), \
                patch('tkinter.messagebox.askyesno', return_value=False) as usb:
            panel.file_command(':debugfile '+str(source))
            assert usb.called and panel.session is previous and not panel.busy
        with patch('tkinter.messagebox.askyesnocancel', return_value=None):
            panel.file_command(':load '+str(source))
            assert panel.session is previous
        with patch('tkinter.messagebox.askyesnocancel', return_value=False):
            panel.file_command(':load '+str(source))
            settle()
        assert panel.session is not previous and panel.session.journal.cells == ['7*7', zero, 'zero']
    source.write_text('2+3\n12345\n')
    with patch('tkinter.filedialog.askopenfilename', return_value=str(source)):
        panel.load_source(debug=True)
        settle()
    assert panel.session.paused and app.history['prompt_directory'] == home.name
    assert panel.discard_button.winfo_viewable()
    assert list(panel.session.file_rows()) == [('Paused', 1, '2+3'), ('Pending', 2, '12345')]
    def close_review():
        window = root.grab_current()
        if window is None:
            root.after(10, close_review)
            return
        window.cancel()
    root.after(50, close_review)
    panel.review_file()
    with patch('tkinter.messagebox.askyesno', return_value=False):
        panel.discard_button.invoke()
    assert panel.session.loaded
    with patch('tkinter.messagebox.askyesno', return_value=True):
        panel.discard_button.invoke()
        settle()
    assert not panel.session.loaded and panel.session.paused
    assert enter(':continue').endswith('5')
    enter(':debugfile '+str(source))
    enter(':continue')
    assert list(panel.session.file_rows()) == [('Completed', 1, '2+3'), ('Pending', 2, '12345')]
    with patch.object(panel.session, 'port', 'COM3'), patch('studio_interactive.FileReview') as review:
        review.return_value.result = None
        panel.queue_buttons[':resume'].invoke()
        review.assert_called_once_with(panel, ':resume')
        panel.input.insert('1.0', ':resume')
        panel.submit()
        assert not panel.input.get('1.0', 'end-1c')
        panel.nametowidget(panel.file_button.cget('menu')).invoke('Resume loaded file')
        assert review.call_count == 3
        assert not panel.busy and panel.session.loaded
    panel.queue_buttons[':resume'].invoke()
    settle()
    assert not panel.session.loaded
    assert enter(':load "' + str(source) + '"').endswith('12345')
    with patch('tkinter.filedialog.askopenfilename', return_value='') as picker:
        panel.load_source()
        assert picker.call_args.kwargs['initialdir'] == home.name
with patch('tkinter.messagebox.askyesno', return_value=True):
    panel.reset()
choose(1, 'Pico 2 (Simulator)')
block = '#include <hal/board.h>\ngpio_toggle(CVM_LED_GREEN);\ngpio_get(CVM_LED_GREEN)'
with patch.object(panel, 'clipboard_get', return_value=block), patch('studio_interactive.PastePreview') as preview:
    preview.return_value.result = False
    panel.paste_run()
    assert not panel.session
    preview.return_value.result = block.splitlines()
    panel.paste_run()
    settle()
    assert panel.output.get('1.0','end').strip().endswith('1')
    assert len(panel.session.journal.cells) == 3
with patch.object(panel, 'clipboard_get', return_value='badname\ngpio_toggle(CVM_LED_GREEN);'), patch('studio_interactive.PastePreview') as preview:
    preview.return_value.result = ['badname', 'gpio_toggle(CVM_LED_GREEN);']
    panel.paste_run()
    settle()
    assert 'Paste stopped at 1 of 2' in panel.output.get('1.0','end')
    assert panel.batch == ['badname', 'gpio_toggle(CVM_LED_GREEN);']
    assert panel.snapshot()[-1]
    preview.return_value.result = ['42']
    panel.paste_run(True)
    settle()
    assert not panel.batch and panel.session.journal.cells[-1] == '42'
    assert enter('gpio_get(CVM_LED_GREEN)').endswith('1')
panel.expand_button.invoke()
app.new_file('.c', blank=True)
panel.open()
root.update()
assert not panel.standalone and len(app.editors) == 1
# A project can leave only a few lines for the prompt before opening Variables.
panel.inspector.show(True, True)
app.center.sashpos(0, app.center.winfo_height() - 265)
root.update()
if app.history.get('prompt_variables'):
    inspect.variable_button.invoke()
inspect.variable_button.invoke()
settle()
assert table.winfo_viewable() and table.winfo_height() > 35
assert inspect.lines.winfo_viewable()
inspect.variable_button.invoke()
panel.inspector.show(False, True)
assert not inspect.lines.winfo_manager() and inspect.local_view.winfo_manager()
panel.inspector.show(True, False)
assert inspect.lines.winfo_manager() and not inspect.local_view.winfo_manager()
panel.expand_button.invoke()
panel.expand_button.invoke()
root.update()
assert panel.output.yview()[1] > .99
flat = panel.session.export(True, {0,1,2})
assert "example_step_" not in flat and "gpio_toggle" in flat and "42" not in flat
panel.program('copy')
source = panel.clipboard_get()
assert '#include <hal/board.h>' in source and 'replcell' not in source
assert 'gpio_toggle' in source and 'int main(void)' in source
panel.program('file')
root.update()
buf = app.editors[app.session.active].buf
assert buf.untitled and buf.dirty and buf.text == source
assert buf.execution.board == 'sim-pico2' and not buf.execution.usb
with patch.object(app, 'choose_project_folder', return_value=str(Path(home.name)/'led')), \
        patch.object(app, 'confirm', return_value=True):
    panel.program('project')
    root.update()
assert app.session.project and not app.session.plan.desktop
assert app.session.buffers[0].text == source
app.session.execute('build')
choose(0, 'BASIC', True)
choose(1, 'Desktop VM')
enter('PRINT 42')
assert 'PRINT 42' in panel.session.export(True)
enter('DIM score = 21')
enter('PRINT score*2')
flat = panel.session.export(True, {1, 2})
assert 'GLOBAL score' in flat and 'example_step_' not in flat and 'PRINT 42' not in flat
with patch.object(app, 'choose_project_folder', return_value=str(Path(home.name)/'answer')), patch('studio_interactive.ProgramPreview') as preview:
    preview.return_value.result = flat
    panel.program('project', preview=True)
    root.update()
assert app.session.project and app.session.plan.desktop
assert app.session.buffers[0].path.name == 'main.bas'
app.session.execute('run')
assert '42' in app.session.console
root.destroy()
assert panel.session.peer.closed

from studio_repl_integer import inspect_integer as inspect_word, Unsigned
for basic in (False, True):
    assert inspect_word("21+2147483647", {}, basic) == -2147483628
    assert inspect_word("n=21 AND NOT n<>21" if basic else "n==21 && !(n!=21)", {"n":21}, basic) == 1
assert inspect_word("0xffffffffU >> 31", {}) == 1
assert inspect_word("n > -1", {"n": Unsigned(1)}) == 0
assert inspect_word("1 || 1/0", {}) == 1
assert inspect_word("~0 & (1<<4)", {}) == 16
for invalid in ("n++", "n=2", "n()", "1<<32"):
    try:
        inspect_word(invalid, {"n": 1})
        assert False
    except ValueError:
        pass

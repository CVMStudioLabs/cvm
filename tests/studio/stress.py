"""Measure Tk load and edit time, then exercise recovery on a large project."""
import json
from pathlib import Path
import sys
import tempfile
from time import perf_counter
import tkinter as tk
from unittest.mock import patch

sys.path.insert(0, str(Path(sys.argv[1]).resolve()))
import studio_editing as editing
from studio_desktop import Desktop
from studio_session import create
import studio_workspace as workspace

with tempfile.TemporaryDirectory(prefix='Studio stress ') as tmp:
    folder = Path(tmp)/'test project'
    workspace.user_directory = lambda: folder/'prefs'
    path = create('desktop', folder)
    data = json.loads(path.read_text())
    headers = ['h%d.h' % i for i in range(64)]
    for name in headers:
        (folder/name).write_text('extern int value;\n')
    data['build']['headers'] = headers
    path.write_text(json.dumps(data))
    source = folder/data['source']
    source.write_text('/* line */\n' * 10000 + source.read_text())
    start = perf_counter()
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    root.tk.call('tk', 'scaling', 2.0)
    app = Desktop(root)
    root.geometry('850x560')
    app.load(path)
    root.update()
    loaded = perf_counter()
    editor = app.editors[0]
    for button in app.buttons.values():
        assert button.winfo_ismapped() and button.winfo_width() >= button.winfo_reqwidth()
    assert app.host.winfo_viewable() and not app.values.winfo_viewable()
    app.panes.enter("debug")
    root.update()
    assert app.values.winfo_viewable()
    app.panes.enter("edit")
    assert len(app.editors) == 65
    assert 'comment' in editor.text.tag_names('10000.3')
    assert 'keyword' in editor.text.tag_names('10003.0')
    editor.points.add(10)
    editor.anchor_points()
    editor.text.insert('1.0', '/* inserted */\n')
    root.update()
    assert editor.points == {11}
    print('Tk and load %.3fs, edit %.3fs' % (loaded - start, perf_counter() - loaded))
    editing.checkpoint(app)
    saved = source.read_bytes()
    editor.text.edit_undo()
    root.update()
    with patch('studio_editing.messagebox.askyesno', return_value=True):
        editing.recover(app)
    root.update()
    assert editor.buf.dirty and editor.buf.text.startswith('/* inserted */')
    assert source.read_bytes() == saved
    editing.discard(app)
    root.destroy()

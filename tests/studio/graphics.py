"""Compare paused guest pixels with panel output, optionally on an attached Pico 2."""
import os
from pathlib import Path
import sys
import tempfile
import time
import tkinter as tk
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
from studio_desktop import Desktop
from studio_code import argument_hint, peripheral_signature, C_NAMES
from studio_basic import GRAPHICS

for function in GRAPHICS:
    assert function.lower() in C_NAMES
    for basic in (True, False):
        hint = peripheral_signature(function if basic else function.lower(), basic)
        assert ')  ' in hint, hint
        assert '[scale]' in argument_hint('gfx_text(f(1,2), 3, "a,b", ', basic)
        assert not argument_hint('gfx_show()', basic)
assert not argument_hint('REM gfx_text(', True)
assert not argument_hint('/* gfx_text(', False)
assert not argument_hint('// gfx_text(', False)
assert not argument_hint('GFX_RECT(', False)
assert '[width]' in argument_hint('gfx_rect(1, /* , */ 2, ', False)
from studio_session import create
from studio_monitor_client import Client

port = sys.argv[3] if len(sys.argv) == 4 and sys.argv[2] == '--physical' else None


def wait(condition):
    deadline = time.monotonic() + 45
    while not condition():
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline, (app.status.get(), app.session.build)
    root.update()


def inspect(example):
    path = create(example, Path(folder)/example)
    app.load(path)
    root.update()
    editor = app.editors[0]
    row = next(i for i, line in enumerate(editor.buf.text.splitlines(), 1)
               if 'gfx_show()' in line.lower())
    editor.text.focus_force()
    root.update()
    editor.text.mark_set('insert', editor.text.search('gfx_text(', '1.0', nocase=True) + '+9c')
    editor.text.see('insert')
    root.update()
    editor.text.event_generate('<KeyRelease-parenleft>')
    root.update()
    assert editor.tip and '[x]' in editor.tip_label['text']
    editor.text.event_generate('<KeyRelease-Escape>')
    root.update()
    assert not editor.tip
    editor.text.mark_set('insert', editor.text.search('gfx_show', '1.0', nocase=True) + '+3c')
    app.code.signature()
    assert 'transfer changed pages' in app.status.get().lower(), app.status.get()
    editor.text.event_generate('<F1>')
    root.update()
    win = next(w for w in root.winfo_children() if isinstance(w, tk.Toplevel)
               and w.title().endswith('Offline manuals'))
    text = next(t for t in win.winfo_children() if isinstance(t, tk.Text))
    assert text.get('insert', 'insert lineend').startswith('gfx_show()')
    assert text.bbox('insert')
    win.destroy()
    editor.text.mark_set('insert', f'{row}.0')
    app.breakpoints()
    expected = None
    for usb in ([False, True] if port else [False]):
        if usb:
            app.build_choices['Target'].invoke('Pico 2 (Hardware)')
            root.update()
            assert app.session.plan.usb
        with patch('studio_monitor.simpledialog.askstring', return_value=port):
            app.buttons['Debug'].invoke()
        wait(lambda: app.ready and not app.pending)
        assert app.canvas_view.image is None
        app.buttons['Continue'].invoke()
        wait(lambda: app.ready and 'breakpoint' in app.status.get())
        view = app.canvas_view
        assert view.image and '8 dirty pages' in view.caption.get(), view.caption.get()
        app.canvas_button.invoke()
        root.update()
        assert view.window.winfo_viewable()
        pixels = root.tk.call(str(view.image), 'data')
        if usb:
            assert 'No physical readback' in view.legend.get() and view.panel is None
            assert expected == pixels and not app.panel_view.image
        else:
            assert 'cyan on' in view.legend.get() and '· 0 differ' not in view.legend.get()
            assert view.scaled.get(0, 0) == (41, 210, 255)
            view.view.event_generate('<Motion>', x=view.offset + 1, y=1)
            assert 'x=0  y=0' in view.cursor.get() and 'simulated 0' in view.cursor.get()
            expected = pixels
            assert 'Blank' in app.panel_view.caption.get()
        app.buttons['Next'].invoke()
        wait(lambda: app.ready)
        assert '0 dirty pages' in view.caption.get(), view.caption.get()
        if not usb:
            assert '· 0 differ' in view.legend.get(), view.legend.get()
            assert root.tk.call(str(app.panel_view.image), 'data') == expected
        if not app.halted_debug:
            app.buttons['Continue'].invoke()
            wait(lambda: app.halted_debug)
        assert 'exit code 0' in app.status.get(), app.status.get()
        assert ('physical OLED' if usb else 'simulated OLED') in app.status.get()
        app.buttons['Stop'].invoke()
        wait(lambda: not app.job)
        assert view.window is None and view.image is None
        print(example, 'USB' if usb else 'simulator', 'canvas matches')


with tempfile.TemporaryDirectory() as folder, patch.dict(os.environ, HOME=folder, APPDATA=folder,
                                                        USERPROFILE=folder, XDG_CONFIG_HOME=folder):
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    app = Desktop(root)
    if port:
        with Client(Path(sys.argv[1]), None, port=port) as client:
            before = client.request('DIR')
    try:
        for name in ('graphics', 'basic-graphics'):
            inspect(name)
            path = create(name, Path(folder)/('unsent-' + name))
            source = next(path.parent.glob('graphics.*'))
            source.write_text(source.read_text().replace('gfx_show()', '0').replace('GFX_SHOW()', '0'))
            app.load(path)
            root.update()
            app.buttons['Run'].invoke()
            wait(lambda: not app.job)
            assert 'unsent changes' in app.status.get(), app.status.get()
            app.buttons['Debug'].invoke()
            wait(lambda: app.ready and not app.pending)
            app.buttons['Continue'].invoke()
            wait(lambda: app.halted_debug)
            assert 'unsent changes' in app.status.get(), app.status.get()
            app.buttons['Stop'].invoke()
            wait(lambda: not app.job)
    finally:
        root.destroy()
    if port:
        with Client(Path(sys.argv[1]), None, port=port) as client:
            assert client.request('DIR') == before

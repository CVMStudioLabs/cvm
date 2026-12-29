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
panel.open()
root.update()
assert app.logs.select() == str(panel)


def enter(text):
    panel.input.insert('1.0', text)
    panel.send.invoke()
    deadline = time.monotonic() + 10
    while panel.busy:
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline
    return panel.output.get('1.0', 'end').strip()


assert enter('PRINT 6*7').endswith('42')
panel.recall(-1)
assert panel.input.get('1.0', 'end-1c') == 'PRINT 6*7'
with patch('studio_interactive.messagebox.askyesno', return_value=True):
    panel.reset()
panel.language.set('C')
panel.target.set('Pico 2 (Simulator)')
assert enter('21*2').endswith('42')
assert 'GP25 LOW' in enter(':board')
assert 'Debug next' in enter(':debug')
assert 'Paused at' in enter('6*7')
assert enter(':continue').endswith('42')
assert not app.editors[0].buf.dirty
root.destroy()
assert panel.session.peer.closed

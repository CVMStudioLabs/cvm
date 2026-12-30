"""Exercise Studio's source debugger through the Pico firmware CDC endpoint."""
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import time
import tkinter as tk
import tty
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
from studio_desktop import Desktop
from studio_monitor_client import Client
from studio_session import create, Session


def wait(condition):
    deadline = time.monotonic() + 12
    while not condition():
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline, (app.status.get(), app.views['Debugger'].get('1.0', 'end'))


def invoke(command):
    app.menus['Debug'].invoke(command)
    wait(lambda: app.ready)


def check(port, project, physical_cpu=None):
    global app
    app = Desktop(root)
    path = create('blink', Path(home) / 'Pico test')
    if project:
        app.load(path)
    else:
        app.open_file(path.with_name('blink.c'))
        root.update()
        app.build_choices['Target'].invoke('Pico 2 (Simulator)')
    root.update()
    # Select the physical target through the main toolbar.
    selector = app.selectors[1]
    assert selector.instate(['readonly'])
    selector.set('Pico 2 (Hardware)')
    selector.event_generate('<<ComboboxSelected>>')
    root.update()
    assert app.session.plan.usb
    if project:
        assert Session(path).plan.usb
        assert 'usb' not in app.session.shared_data()
        assert port not in app.session.local.read_text()
    assert app.board_heading.cget('text') == 'PHYSICAL PICO 2'
    with patch('studio_monitor.candidates', return_value={port: 'board-A'}), \
         patch('studio_monitor.simpledialog.askstring', return_value=None) as prompt:
        app.buttons['Run'].invoke()
        assert not app.job and prompt.call_args.kwargs['initialvalue'] == port
    with patch('studio_monitor.candidates', return_value={port: 'board-A'}), \
         patch('studio_monitor.simpledialog.askstring', return_value=port):
        app.buttons['Run'].invoke()
    assert app.job.port == port
    wait(lambda: not app.job)
    assert 'exit code 0' in app.status.get(), app.status.get()
    assert app.views['Console'].get('1.0', 'end-1c') == 'LED on\nLED off\n' * 2
    editor = app.editors[0]
    editor.text.mark_set('insert', '13.0')
    app.breakpoints()
    with patch('studio_monitor.candidates', return_value={port: 'board-A', 'other': 'board-B'}), \
         patch('studio_monitor.simpledialog.askstring') as prompt:
        app.buttons['Debug'].invoke()
        prompt.assert_not_called()
    wait(lambda: app.ready and app.active_points)
    assert app.job.port == port and not app.can_inject()
    assert app.board_heading.cget('text') == 'PHYSICAL PICO 2'
    assert app.clock_label.winfo_manager() and not app.advanced_toggle.winfo_manager()
    assert (physical_cpu or 'Cortex-M33') in app.board_summary.get() and 'Paused' in app.clock.get()
    if not physical_cpu:
        assert 'No applications' in app.board_summary.get()
    invoke('Continue')
    assert editor.text.index('current.first') == '13.0'
    assert 'edge = 0' in app.values.get(0, 'end')
    wait(lambda: 'LED on' in app.views['Console'].get('1.0', 'end'))
    print('USB breakpoint', app.pc, app.locals, flush=True)
    app.send('observe edge')
    wait(lambda: app.ready)
    assert 'edge = 0' in app.inspector.boxes['probe'].get(0, 'end')
    invoke('Step into')
    assert app.inspector.boxes['frame'].size() >= 2
    invoke('Step out')
    invoke('Continue')
    assert 'edge = 1' in app.values.get(0, 'end')
    invoke('Step over')
    invoke('Restart')
    invoke('Continue')
    assert 'edge = 0' in app.values.get(0, 'end')
    app.send('set edge = 2')
    wait(lambda: app.ready)
    assert 'edge = 2' in app.values.get(0, 'end')
    app.send('delete #1')
    wait(lambda: app.ready)
    invoke('Continue')
    wait(lambda: app.exit_status == 0)
    print('USB halt', app.status.get(), flush=True)
    invoke('Restart')
    assert app.paused
    app.stop()
    wait(lambda: app.job is None)
    assert app.usb_port == port
    if physical_cpu:
        return
    with patch('studio_monitor.candidates', return_value={port: 'board-B'}), \
         patch('studio_monitor.simpledialog.askstring', return_value=None) as prompt:
        app.buttons['Run'].invoke()
        prompt.assert_called_once()
        assert app.usb_port is None and not app.job
    with patch('studio_monitor.candidates', return_value={}), \
         patch('studio_monitor.simpledialog.askstring', side_effect=[port, None, 'other', '']):
        def choose():
            app.menus['Build'].invoke('Pico 2 USB port…')
        choose()
        assert app.usb_port == port
        choose()
        assert app.usb_port == port
        choose()
        assert app.usb_port == 'other'
        choose()
        assert app.usb_port is None
    with patch('studio_monitor.candidates', return_value={}), \
         patch('studio_monitor.simpledialog.askstring', return_value=port), \
         patch('studio_job.Client', side_effect=OSError('port busy')):
        app.buttons['Run'].invoke()
        wait(lambda: not app.job)
        assert app.usb_port is None and 'port busy' in app.status.get()
    if project:
        assert port not in app.session.local.read_text()
    assert app.board.get() == 'Pico 2 (Hardware)'
    app.build_choices['Target'].invoke('Pico 2 (Simulator)')
    assert app.board_heading.cget('text') == 'SIMULATOR'
    assert not app.session.plan.usb
    if project:
        assert not Session(path).plan.usb
    with Client(Path(sys.argv[1]), None, port=port) as client:
        assert client.request('DIR') == 'END'


with tempfile.TemporaryDirectory() as home, patch.dict(os.environ, HOME=home, APPDATA=home,
                                                       USERPROFILE=home):
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    if sys.argv[2] == '--physical':
        port, cpu = sys.argv[3:]
        if cpu not in ('Cortex-M33', 'Hazard3'):
            raise SystemExit('Expected Cortex-M33 or Hazard3')
        with Client(Path(sys.argv[1]), None, port=port) as client:
            assert client.request('INFO').split()[3] == cpu
            before = client.request('DIR')
        check(port, True, cpu)
        with Client(Path(sys.argv[1]), None, port=port) as client:
            assert client.request('DIR') == before
        root.destroy()
        sys.exit(0)
    master, slave = pty.openpty()
    tty.setraw(slave)
    peer = subprocess.Popen([sys.argv[2]], stdin=master, stdout=master)
    try:
        check(os.ttyname(slave), sys.argv[3] == 'project')
    finally:
        peer.terminate()
        peer.wait()
        os.close(master)
        os.close(slave)
        root.destroy()

"""Follow the physical Blink tutorial using an isolated USB firmware peer."""
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import time
import tkinter as tk
from tkinter import ttk
import tty
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
from studio_desktop import Desktop
from studio_monitor import connect, oled_capabilities

legacy = oled_capabilities('CVM 0.1.16 pico2 Hazard3 DBG1', 'I2C0 GP4/GP5 allowed=48,3c,3d')
assert '0x3C, 0x3D' in legacy and 'Scan unavailable' in legacy and 'No probe' in legacy
assert 'Scan available' in oled_capabilities('SCAN1', 'I2C0 allowed=3d')
assert 'not reported' in oled_capabilities('NOSCAN1', '')
from studio_settings import Wizard, Settings


def wait(done):
    deadline = time.monotonic() + 15
    while True:
        root.update()
        if done():
            return
        assert time.monotonic() < deadline, app.status.get()
        time.sleep(.01)


def find(parent, cls, label=None):
    for child in parent.winfo_children():
        if isinstance(child, cls) and (label is None or child.cget("text") == label):
            return child
        match = find(child, cls, label)
        if match:
            return match


def walkthrough(base):
    guide = connect(app)
    save = find(guide, ttk.Button, "Save monitor UF2…")
    exported = base/"monitor test.uf2"
    with patch("studio_firmware.monitor_image", return_value=b"sample UF2"), \
         patch("studio_monitor.filedialog.asksaveasfilename", side_effect=["", str(exported)]):
        save.invoke()
        assert not exported.exists()
        save.invoke()
        assert exported.read_bytes() == b"sample UF2"
    cpu = find(guide, ttk.Combobox)
    assert cpu.get() == 'Arm Cortex-M33'
    cpu.set('RISC-V Hazard3')
    with patch('studio_firmware.monitor_image', return_value=b'hazard') as image, \
         patch('studio_monitor.filedialog.asksaveasfilename', return_value=str(exported)) as dialog:
        save.invoke()
        assert image.call_args.args[-1] == 'riscv'
        assert dialog.call_args.kwargs['initialfile'] == 'cvmmon-pico2-riscv.uf2'
        assert exported.read_bytes() == b'hazard'
    # The selected file never overrides the connected board's identity.
    test = find(guide, ttk.Button, "Test connection")
    test.invoke()
    wait(lambda: test.instate(["!disabled"]))
    assert "Cortex-M33" in app.board_summary.get()
    assert find(guide, ttk.Button, "Monitor details…").winfo_ismapped()
    assert cpu.get() == 'Arm Cortex-M33'
    scan = find(guide, ttk.Button, "Scan I²C bus…")
    with patch("studio_monitor.messagebox.askokcancel", return_value=False), \
         patch("studio_monitor.Client") as client:
        scan.invoke()
        client.assert_not_called()
    with patch("studio_monitor.messagebox.askokcancel", return_value=True), \
         patch("studio_monitor.messagebox.showinfo") as info:
        scan.invoke()
        wait(lambda: scan.instate(["!disabled"]))
        assert "possible SSD1306" in info.call_args.args[1]
    find(guide, ttk.Button, "New Blink project…").invoke()
    wizard = find(root, Wizard)
    assert wizard.target.get() == "Pico 2 (Hardware)"
    assert wizard.template.get() == "Blink LED"
    wizard.location.set(str(base))
    wizard.name.set("FirstBlink")
    wizard.choose()
    root.update()
    assert app.session.plan.usb
    dialog = connect(app)
    button = find(dialog, ttk.Button, "Scan I²C bus…")
    with patch("studio_monitor.messagebox.askokcancel", return_value=True), \
         patch("studio_monitor.messagebox.showinfo"), \
         patch("studio_monitor.Client.scan_addresses", return_value=(60, 61, 72)):
        button.invoke()
        wait(lambda: button.instate(["!disabled"]))
    assert not find(dialog, ttk.Button, "Review OLED 0x48…")
    assert find(dialog, ttk.Button, "Review OLED 0x3D…")
    find(dialog, ttk.Button, "Review OLED 0x3C…").invoke()
    settings = find(root, Settings)
    assert settings.oled.get() == "0x3c" and settings.devices['ssd1306'].get()
    assert settings.tabs.tab(settings.tabs.select(), 'text') == 'Hardware'
    settings.destroy()
    assert 'ssd1306' not in app.session.plan.devices
    app.buttons["Run"].invoke()
    wait(lambda: not app.job)
    assert app.views["Console"].get("1.0", "end-1c") == "LED on\nLED off\n" * 2
    editor = app.editors[0]
    line = editor.text.search("delay_ms(250)", "1.0")
    editor.text.mark_set("insert", line)
    app.breakpoints()
    app.buttons["Debug"].invoke()
    wait(lambda: app.ready and app.active_points)
    app.buttons["Continue"].invoke()
    wait(lambda: app.ready and "edge = 0" in app.values.get(0, "end"))
    app.buttons["Stop"].invoke()
    wait(lambda: not app.job)
    app.menus["Build"].invoke("Install application…")
    panel = app.monitor
    wait(lambda: hasattr(panel, "dialog"))
    dialog = panel.dialog
    assert dialog.name.get() == "blink" and not dialog.run
    dialog.startup.set(True)
    with patch("studio_monitor.messagebox.askyesno", return_value=True):
        dialog.commit()
    wait(lambda: not panel.busy)
    assert panel.table.set("blink", "Startup") == "Automatic"
    assert "LED on" not in panel.console.get("1.0", "end")
    panel.buttons["Reboot"].invoke()
    wait(lambda: not panel.busy and not panel.playing)
    assert panel.console.get("1.0", "end").count("LED on") == 2
    panel.buttons["Verify"].invoke()
    wait(lambda: not panel.busy)
    assert "build matches" in panel.table.set("blink", "Status")
    panel.destroy()


with tempfile.TemporaryDirectory() as home, patch.dict(os.environ, HOME=home,
        XDG_CONFIG_HOME=home, APPDATA=home, USERPROFILE=home):
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    app = Desktop(root)
    master, slave = pty.openpty()
    tty.setraw(slave)
    peer = subprocess.Popen([sys.argv[2]], stdin=master, stdout=master)
    try:
        port = os.ttyname(slave)
        with patch("studio_monitor.candidates", return_value={port: "test-board"}), \
             patch("studio_monitor.simpledialog.askstring", return_value=port) as prompt:
            walkthrough(Path(home))
            prompt.assert_called_once()
    finally:
        root.destroy()
        peer.terminate()
        peer.wait()
        os.close(master)
        os.close(slave)

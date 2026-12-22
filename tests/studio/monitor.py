"""Exercise hosted deployment and optional USB loopback against a real SDK."""
import os
from pathlib import Path
import sys
import tempfile
import time
import tkinter as tk
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
from studio_desktop import Desktop
from studio_session import create


def wait(condition):
    deadline = time.monotonic() + 12
    while not condition():
        root.update()
        time.sleep(.01)
        assert time.monotonic() < deadline, (panel.state_text.get(), app.status.get(), output())


def output():
    return panel.console.get("1.0", "end")


def press(label):
    panel.buttons[label].invoke()
    wait(lambda: not panel.busy and not app.job)


with tempfile.TemporaryDirectory() as home, patch.dict(os.environ, HOME=home, APPDATA=home,
                                                       USERPROFILE=home):
    root = tk.Tk()
    root.report_callback_exception = lambda typ, exc, tb: sys.exit(str(exc))
    app = Desktop(root)
    blink = create("blink", Path(home) / "Standalone").with_name("blink.c")
    app.open_file(blink)
    root.update()
    assert app.board.get() == "Desktop VM"
    app.build_choices["Target"].invoke("Pico 2 (Simulator)")
    root.update()
    assert app.session.plan.options[1] == "sim-pico2"
    assert "--gc-sections" in app.session.plan.flags
    app.start("build")
    wait(lambda: not app.job)
    assert app.status.get() == "Build passed", app.status.get()
    other = Path(home) / "other.c"
    other.write_text("int main(void) { return 0; }")
    app.open_file(other)
    root.update()
    assert app.board.get() == "Desktop VM"
    app.tabs.select(0)
    root.update()
    assert app.board.get() == "Pico 2 (Simulator)"
    app.load(create("thermometer", Path(home) / "Demo"))
    root.update()
    build = app.menus["Build"]
    assert all(build.entrycget(i, "label") not in ("Hosted monitor…", "Simulated Device Monitor…")
               for i in range(build.index("end") + 1) if build.type(i) != "separator")
    app.menus["Developer Tools"].invoke("Simulated Device Monitor…")
    assert app.monitor.title() == "Simulated Device Monitor" and not app.monitor.port
    panel = app.monitor
    wait(lambda: not panel.busy)
    assert panel.buttons["Stop"].instate(["disabled"])
    for key in ("Pause", "Continue", "Step", "Regs", "Verify", "Delete", "Autorun", "Run"):
        assert panel.buttons[key].instate(["disabled"]), key
    assert panel.oled == 0x3d and "MON1" in output(), output()
    panel.name.set("demo")
    press("Build & run")
    wait(lambda: "halted" in panel.state_text.get())
    assert "result=0 " in panel.state_text.get() and "25 C" in output(), output()
    press("Verify")
    assert not panel.advanced.winfo_manager()
    panel.toggle_advanced()
    assert panel.advanced.winfo_manager()
    press("Instruction Debug")
    assert "paused" in panel.state_text.get()
    assert panel.buttons["Continue"].instate(["!disabled"])
    assert panel.buttons["Delete"].instate(["disabled"])
    press("Step")
    press("Regs")
    assert "depth=0" in output()
    press("Stop")
    assert panel.buttons["Stop"].instate(["disabled"])
    panel.name.set("second")
    press("Build & instruction debug")
    assert "paused" in panel.state_text.get(), output()
    press("Stop")
    assert "second" in panel.slots.get()
    panel.destroy()
    if len(sys.argv) > 2:
        import pty
        import subprocess
        import tty
        master, slave = pty.openpty()
        tty.setraw(slave)
        peer = subprocess.Popen([sys.argv[2]], stdin=master, stdout=master)
        try:
            from studio_monitor import inspect_device, connect
            guide = connect(app)
            assert guide.title() == "Connect your Pico 2"
            guide.destroy()
            info, devices, status, directory = inspect_device(os.ttyname(slave))
            assert "DBG1" in info and "GP25" in devices and not directory
            assert status.startswith("idle ")
            with patch("studio_monitor.candidates", return_value={}), \
                 patch("studio_monitor.simpledialog.askstring", return_value="/missing"), \
                 patch("studio_monitor_client.UsbPort", side_effect=FileNotFoundError()):
                app.menus["Build"].invoke("Hardware Device Monitor…")
                panel = app.monitor
                wait(lambda: panel.closed)
                assert "Port not found" in output() and "/missing" in output()
                assert app.usb_port is None
                panel.destroy()
            with patch("studio_monitor.candidates", return_value={"COM4": "A", "COM5": "B"}), \
                 patch("studio_monitor.simpledialog.askstring", return_value=None) as prompt:
                app.menus["Build"].invoke("Hardware Device Monitor…")
                assert not app.monitor.winfo_exists()
                assert prompt.call_args.kwargs["initialvalue"] == ""
                assert "COM4, COM5" in prompt.call_args.args[1]
            with patch("studio_monitor.candidates", return_value={}), \
                 patch("studio_monitor.simpledialog.askstring", return_value=os.ttyname(slave)) as prompt:
                app.menus["Build"].invoke("Hardware Device Monitor…")
            assert prompt.call_args.kwargs["initialvalue"] == ""
            panel = app.monitor
            wait(lambda: not panel.busy)
            assert panel.title() == "Hardware Device Monitor" and panel.port == os.ttyname(slave)
            assert "Cortex-M33" in output() and panel.ram.get(), output()
            press("Build & run")
            assert "Pico 2 (Hardware)" in panel.state_text.get()
            app.build_choices["Target"].invoke("Pico 2 (Hardware)")
            wait(lambda: panel.source[2])
            press("Build & run")
            wait(lambda: "halted" in panel.state_text.get())
            assert "25 C" in output() and "No applications" in panel.slots.get()
            panel.ram.set(False)
            panel.name.set("demo")
            press("Build & instruction debug")
            assert "paused" in panel.state_text.get() and "demo" in panel.slots.get()
            assert "demo" in app.board_summary.get()
            press("Stop")
            with patch("studio_monitor.messagebox.askyesno", return_value=False) as replace:
                press("Build & run")
                assert str(app.session.path) in replace.call_args.args[1]
            app.menus["Build"].invoke("Install application…")
            wait(lambda: hasattr(panel, "dialog"))
            draft = panel.dialog
            draft.name.set("-")
            draft.commit()
            assert "reserved" in draft.error.get()
            draft.destroy()
            assert len(panel.directory) == 1
            app.menus["Build"].invoke("Install and run…")
            wait(lambda: panel.dialog is not draft)
            panel.dialog.name.set("second")
            panel.dialog.startup.set(True)
            with patch("studio_monitor.messagebox.askyesno", return_value=True):
                panel.dialog.commit()
            wait(lambda: not panel.busy and not panel.playing)
            assert "second" in panel.slots.get() and "autorun" in panel.slots.get()
            assert "Installed second" in output()
            assert panel.table.set("second", "Startup") == "Automatic"
            press("Verify")
            assert "build matches" in panel.table.set("second", "Status"), output()
            length = panel.table.set("second", "Bytes")
            assert "unavailable" in panel.comparison(length, None)
            assert "differs" in panel.comparison(length, "not-a-match")
            assert "different size" in panel.comparison(1, None)
            panel.table.selection_set("demo")
            root.update()
            assert panel.name.get() == "demo"
            press("Disable autorun")
            assert panel.table.set("second", "Startup") == "Manual"
            with patch("studio_monitor.messagebox.askyesno", return_value=True):
                press("Delete")
            assert not panel.table.exists("demo") and panel.table.exists("second")
            panel.buttons["Source debug"].invoke()
            wait(lambda: app.ready)
            assert not panel.winfo_exists() and not panel.worker.is_alive()
            app.stop()
            wait(lambda: not app.job)
            app.menus["Build"].invoke("Manage installed applications…")
            panel = app.monitor
            wait(lambda: not panel.busy)
            app.load(create("timer", Path(home) / "Other"))
            wait(lambda: panel.name.get() == "timer")
            assert panel.ram.get() and not panel.source[2]
            panel.destroy()
        finally:
            peer.terminate()
            peer.wait()
            os.close(master)
            os.close(slave)
    root.destroy()

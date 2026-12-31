"""Hosted or USB Pico 2 monitor. Only the Tk thread owns widgets and editor state."""
import codecs
import queue
import re
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk
from tkinter.scrolledtext import ScrolledText

from cvmproject import BIN, user_directory
from studio_monitor_client import Client, MonitorError, fingerprint, board_summary, processor
from studio_ports import candidates


def serve(commands, results, flash, oled, port=None):
    """Serialize transfers, execution and console polling on a single connection."""
    try:
        if not port:
            flash.parent.mkdir(parents=True, exist_ok=True)
        with Client(BIN, flash, oled=oled, port=port) as client:
            while True:
                item = commands.get()
                if item is None:
                    return
                op, args, image = item
                try:
                    if image:
                        client.upload(image, args[0], ram=args[0] == "-")
                    if op == "INSTALL" and image:
                        name, startup, run = args
                        text = "Installed " + name
                        try:
                            client.request("VERIFY", name)
                            text += " · verified"
                            if startup:
                                client.request("AUTORUN", startup)
                            if run:
                                client.request("RUN", name)
                        except MonitorError as exc:
                            if client.closed:
                                raise
                            text += " · follow-up failed: " + str(exc)
                    else:
                        text = client.request(op, *args) if op else ""
                    verified = None
                    if op == "VERIFY" and len(args) == 1:
                        checksum = None
                        if "CHECKSUM" in client.request("HELP").split():
                            checksum = client.request("CHECKSUM", args[0])
                        verified = (args[0], checksum)
                    status = client.request("STATUS")
                    output = bytearray()
                    for _ in range(16):
                        data = client.read()
                        if not data:
                            break
                        output.extend(data)
                    directory = client.request("DIR").splitlines()[:-1]
                    results.put((text, status, output, directory, verified))
                except MonitorError as exc:
                    if client.closed:
                        raise
                    results.put(str(exc))
    except (MonitorError, OSError) as exc:
        results.put(("Disconnected. " + str(exc),))


def forget_port(app):
    app.usb_port = app.usb_serial = None
    app.board_summary.set("")
    if app.session and app.session.plan and app.session.plan.usb:
        app.devices.configure(text="Run or Debug to choose a USB port")


def choose_port(app, title, purpose, change=False):
    """Keep the choice in this Studio window. Recheck identity before reuse."""
    ports = candidates()
    if app.usb_port:
        # None denotes a manually entered port absent from discovery.
        if ports.get(app.usb_port) != app.usb_serial:
            forget_port(app)
            purpose += "\nThe previous USB device changed or is unavailable."
        elif not change:
            return app.usb_port
    hint = "Serial port (e.g. /dev/ttyACM0, /dev/cu.usbmodem… or COM4)"
    if len(ports) > 1:
        hint = "Multiple Pico ports detected. Enter one of these or another port.\n" + ", ".join(ports)
    initial = app.usb_port or (next(iter(ports)) if len(ports) == 1 else "")
    selected = simpledialog.askstring(title, purpose + "\n" + hint, parent=app.root,
                                      initialvalue=initial)
    if selected is None:
        return ""
    port = selected.strip()
    if port:
        if app.usb_port != port:
            app.board_summary.set("")
        app.usb_port, app.usb_serial = port, ports.get(port)
        if app.session and app.session.plan and app.session.plan.usb:
            app.devices.configure(text=port)
    elif change:
        forget_port(app)
    return port


def change_port(app):
    """Change or clear the session choice without opening a device."""
    panel = getattr(app, "monitor", None)
    if panel and panel.winfo_exists() and panel.port:
        panel.lift()
        panel.state_text.set("Close this monitor before changing the USB port.")
        return
    choose_port(app, "Pico 2 USB port",
                "Use this port until Studio closes. Clear the field to ask again.", change=True)


def execution_port(app, action):
    interactive = getattr(app, 'interactive', None)
    if interactive and interactive.session and interactive.session.port:
        app.status.set('Reset Interactive to release the Pico 2 USB port first.')
        return ''
    panel = getattr(app, "monitor", None)
    if panel and panel.winfo_exists() and panel.port:
        if not panel.closed and (panel.busy or panel.active):
            panel.lift()
            message = "Stop the monitor guest first." if panel.active else "Wait for the monitor request to finish."
            app.status.set(message)
            panel.state_text.set(message)
            return ""
        panel.destroy()
    if panel and panel.port and panel.worker.is_alive():
        # An idle worker has already been sent its shutdown token.
        panel.worker.join(timeout=0.15)
        if panel.worker.is_alive():
            app.status.set("USB is still disconnecting. Retry when the port is released.")
            return ""
    return choose_port(app, action.capitalize() + " on Pico 2 over USB",
                       "Upload to RAM and " + action + " on the physical Pico 2.")


def inspect_device(port):
    """Query firmware and directory without reading guest output or changing flash."""
    with Client(BIN, None, port=port) as client:
        info = client.request("INFO")
        devices = client.request("DEVICES")
        status = client.request("STATUS")
        directory = client.request("DIR").splitlines()[:-1]
    return info, devices, status, directory


def oled_capabilities(info, devices):
    """Describe permissions separately from any electrical test."""
    fields = devices.split()
    permissions = next((s[8:].lower().split(',') for s in fields if s.startswith('allowed=')), [])
    oled = ', '.join('0x' + a.upper() for a in ('3c', '3d') if a in permissions)
    bus = ('I²C0 · OLED addresses permitted: ' + (oled or 'none reported')
           if 'I2C0' in fields else 'I²C0 not reported')
    scan = ('Scan available (SCAN1)' if 'SCAN1' in info.split() else
            'Scan unavailable. Save upgrade UF2… for SCAN1. Run and Debug need no scan.')
    return bus + ' · No probe performed.\n' + scan


def review_oled(app, session, address):
    """Stage an acknowledged address. Only Save settings makes it persistent."""
    from studio_settings import Settings
    if app.job or app.session is not session or not session.project or not session.plan or session.plan.desktop:
        return False
    settings = Settings(app)
    settings.devices['ssd1306'].set(True)
    settings.oled.set(hex(address))
    settings.add_library('peripherals')
    settings.tabs.select(next(tab for tab in settings.tabs.tabs()
                              if settings.tabs.tab(tab, 'text') == 'Hardware'))
    return True


def connect(app):
    """Offer offline instructions and an explicit, short-lived serial test."""
    from studio_help import manual
    from studio_settings import Wizard, USB_TARGET

    win = tk.Toplevel(app.root)
    win.title("Connect your Pico 2")
    win.transient(app.root)
    body = ttk.Frame(win, padding=18)
    body.pack(fill="both", expand=True)
    for title, text in (
            ("1   Prepare a non-wireless Raspberry Pi Pico 2",
             "Test an existing monitor first. For a new install or a CELL1 update, back up board data. "
             "Choose Save monitor UF2… and save it on your computer. Hold BOOTSEL while connecting a Micro-USB data cable. Release it and copy "
             "the saved UF2 to RP2350. This replaces existing firmware."),
            ("2   Test USB",
             "Wait for the drive to disappear. Close serial terminals and device monitors. "
             "Confirm the board’s serial port. On Linux, check serial group access after login."),
            ("3   Try Blink LED",
             "Create a Debug project. F5 runs in RAM. Set a breakpoint on delay_ms, "
             "press F6 and Continue. Stop before installing to flash.")):
        ttk.Label(body, text=title, font=("TkDefaultFont", 11, "bold")).pack(anchor="w", pady=5)
        ttk.Label(body, text=text, wraplength=500).pack(anchor="w")
    choices = {"Arm Cortex-M33": "arm", "RISC-V Hazard3": "riscv"}
    row = ttk.Frame(body)
    row.pack(anchor="w", pady=(10, 0))
    ttk.Label(row, text="Firmware processor  ").pack(side="left")
    cpu = ttk.Combobox(row, values=tuple(choices), state="readonly", width=20)
    cpu.current(0)
    selected = tk.BooleanVar(value=False)
    cpu.bind("<<ComboboxSelected>>", lambda event: selected.set(True))
    cpu.pack(side="left")
    result = tk.StringVar(value="Selection affects Save monitor UF2 only. Test connection reads the running processor.")
    ttk.Label(body, textvariable=result, wraplength=500).pack(anchor="w", pady=12)
    actions = ttk.Frame(body)
    actions.pack(anchor="w")

    def save_monitor():
        from cvmproject import VERSION
        from studio_firmware import MONITORS, monitor_image
        arch = choices[cpu.get()]
        try:
            data = monitor_image(BIN, VERSION, arch)
            path = filedialog.asksaveasfilename(parent=win, title="Save monitor to your computer",
                                              initialfile=MONITORS[arch][0], defaultextension=".uf2",
                                              filetypes=[("Pico 2 firmware", "*.uf2")])
            if path:
                with open(path, "wb") as output:
                    output.write(data)
                result.set("Saved " + path + ". Follow step 1 to copy it to the RP2350 drive.")
        except FileNotFoundError:
            target = "pico2" if arch == "arm" else "pico2-riscv"
            result.set(f"Monitor unavailable. Use the packaged Studio release or build the {target} target.")
        except (OSError, ValueError) as exc:
            result.set(str(exc))

    def blink():
        win.destroy()
        wizard = Wizard(app)
        if getattr(app.session, 'language', None) == 'basic':
            wizard.language.set('BASIC')
        wizard.target.set(USB_TARGET)
        wizard.mode.set("Debug")
        wizard.template.set("Blink LED")

    def test(scan=False):
        panel = getattr(app, "monitor", None)
        if app.job or (panel and panel.winfo_exists()):
            result.set("Stop the active job and close the device monitor before testing.")
            return
        interactive = getattr(app, 'interactive', None)
        if interactive and interactive.session and interactive.session.port:
            result.set("Reset Interactive to release the Pico 2 USB port first.")
            return
        if scan and not messagebox.askokcancel(
                "Scan I²C bus",
                "Probe GP4/GP5 addresses 0x08–0x77 with no data bytes? "
                "Use only an idle, single-controller bus. Address probes can affect some devices. "
                "The scan will not change project settings.", parent=win):
            return
        port = choose_port(app, "Scan I²C bus" if scan else "Test connection",
                           "Probe GP4/GP5." if scan else "Read Pico 2 firmware and capabilities.",
                           change=not scan)
        if not port:
            return
        session = app.session
        for child in candidates.winfo_children():
            child.destroy()
        details.pack_forget()
        save.configure(text="Save monitor UF2…")
        replies = queue.Queue()

        def probe():
            try:
                if scan:
                    with Client(BIN, None, port=port) as client:
                        replies.put((client.scan_addresses(),))
                else:
                    replies.put(inspect_device(port))
            except (OSError, MonitorError) as exc:
                replies.put(str(exc))

        def finish():
            if replies.empty():
                win.after(50, finish)
                return
            win.grab_release()
            win.protocol("WM_DELETE_WINDOW", win.destroy)
            for button in actions.winfo_children():
                button.configure(state="normal")
            reply = replies.get()
            if isinstance(reply, str):
                forget_port(app)
                result.set(reply)
                return
            if scan:
                messagebox.showinfo("I²C0 · GP4 SDA / GP5 SCL",
                                    "Address matches are hints, not device identification.\n\n" +
                                    Client.describe_scan(reply[0]) + "\n\nOLED address: Project settings → Hardware",
                                    parent=win)
                result.set("Scan complete. Guest access still follows the monitor allowlist.")
                if session and session.project and session.plan and not session.plan.desktop:
                    def review(address):
                        if review_oled(app, session, address):
                            win.destroy()
                        else:
                            result.set("Project changed or busy. Stop and scan again.")
                    for address in reply[0]:
                        if address in (0x3c, 0x3d):
                            result.set("Acknowledged, device type unknown. Review then Save settings to apply.")
                            ttk.Button(candidates, text=f"Review OLED 0x{address:02X}…",
                                       command=lambda a=address: review(a)).pack(side="left")
                return
            info, devices, status, directory = reply
            app.device_snapshot(info, directory)
            debug = "Source debugging available" if "DBG1" in info.split() else "Update UF2 for source debugging"
            if processor(info) and not selected.get():
                cpu.current(1 if 'Hazard3' in info.split() else 0)
            save.configure(text="Save monitor UF2…" if 'SCAN1' in info.split() else "Save upgrade UF2…")
            summary = board_summary(info, port)
            details.configure(command=lambda: messagebox.showinfo(
                "Monitor details", summary + "\n" + devices, parent=win))
            details.pack(side="left", padx=6)
            result.set(f"Test passed · {summary.splitlines()[0]}\n{summary.splitlines()[1]} · {debug}\n"
                       + oled_capabilities(info, devices))

        result.set(("Scanning " if scan else "Testing ") + port + "…")
        for button in actions.winfo_children():
            button.configure(state="disabled")
        win.grab_set()
        win.protocol("WM_DELETE_WINDOW", lambda: None)
        threading.Thread(target=probe, daemon=True).start()
        finish()

    candidates = ttk.Frame(body)
    candidates.pack(anchor="w", before=actions)
    files = ttk.Frame(body)
    files.pack(anchor="w", before=actions, pady=5)
    save = ttk.Button(files, text="Save monitor UF2…", command=save_monitor)
    save.pack(side="left")
    details = ttk.Button(files, text="Monitor details…")
    ttk.Button(actions, text="Installation guide", command=lambda: manual(
        app, "pico2", section="install-the-monitor-once")).pack(side="left")
    ttk.Button(actions, text="Test connection", command=test).pack(side="left", padx=6)
    ttk.Button(actions, text="Scan I²C bus…", command=lambda: test(True)).pack(side="left", padx=3)
    ttk.Button(actions, text="New Blink project…", command=blink).pack(side="left")
    return win


def install(app, run=False):
    """Reuse the single serial owner and wait for its directory before building."""
    if not app.session or not app.session.plan or not app.session.plan.usb or app.job:
        return
    panel = show(app, usb=True)
    if panel:
        if panel.busy and not panel.info:
            panel.pending_install = run
        else:
            panel.prepare_install(run)


class InstallDialog(tk.Toplevel):
    """Confirm an immutable build, slot name and startup policy before upload."""
    def __init__(self, panel, image, run):
        super().__init__(panel)
        self.panel, self.image, self.run = panel, image, run
        self.source = panel.source
        self.title("Install and run" if run else "Install application")
        self.transient(panel)
        body = ttk.Frame(self, padding=16)
        body.pack(fill="both", expand=True)
        self.names = [row.split()[0] for row in panel.directory]
        self.boot = next((row.split()[0] for row in panel.directory if row.endswith(" autorun")), "")
        self.name = tk.StringVar(self, panel.name.get())
        self.startup = tk.BooleanVar(self, self.name.get() == self.boot)
        limit = re.search(r"max_image=(\d+)", panel.info)
        self.limit = int(limit.group(1)) if limit else 131072
        for line in (str(self.source[0]), "Pico 2 flash · " + panel.port,
                     f"{len(image):,} bytes of {self.limit:,} per slot · {2-len(self.names)} of 2 slots free",
                     "Current startup: " + (self.boot or "none"), "Application name"):
            ttk.Label(body, text=line, wraplength=460).pack(anchor="w", pady=3)
        self.selector = ttk.Combobox(body, values=self.names, textvariable=self.name, width=36)
        self.selector.pack(fill="x")
        self.name.trace_add("write", lambda *_: self.startup.set(self.name.get() == self.boot))
        ttk.Checkbutton(body, text="Run automatically at startup", variable=self.startup).pack(anchor="w", pady=8)
        self.error = tk.StringVar()
        ttk.Label(body, textvariable=self.error, wraplength=430).pack(anchor="w")
        ttk.Button(body, text=self.title(), command=self.commit).pack(side="right")
        ttk.Button(body, text="Cancel", command=self.destroy).pack(side="right", padx=6)
        self.grab_set()
        self.bind("<Escape>", lambda event: self.destroy())

    def commit(self):
        panel, name = self.panel, self.name.get()
        if panel.context() != self.source or panel.busy or panel.active or panel.closed:
            self.error.set("Deployment context changed. Cancel and build again.")
            return
        if not re.fullmatch("[A-Za-z0-9_-]{1,31}", name) or name == "-":
            self.error.set("Use 1–31 letters, digits, underscores or hyphens. A lone hyphen is reserved.")
            return
        if len(self.image) > self.limit:
            self.error.set("Image exceeds the device limit. Try a Release build.")
            return
        if len(self.names) >= 2 and name not in self.names:
            self.error.set("Both slots are occupied. Select a name to replace or delete an application first.")
            return
        startup = name if self.startup.get() else "-" if self.boot == name else ""
        changes = []
        if name in self.names:
            changes.append("Replace " + name)
        if startup and startup != self.boot:
            changes.append("Startup: " + (self.boot or "none") + " → " + ("none" if startup == "-" else startup))
        if changes and not messagebox.askyesno("Confirm flash changes",
                f"{self.source[0]} → {panel.port} / {name}\n" + "\n".join(changes), parent=self):
            return
        panel.name.set(name)
        panel.submit("INSTALL", name, startup, self.run, image=self.image)
        self.destroy()


def show(app, usb=False):
    """Open the monitor on the selected session port or prompt for one."""
    if app.job and app.job.port:
        app.status.set("Stop USB execution before opening the monitor.")
        return
    window = getattr(app, "monitor", None)
    if window and window.winfo_exists():
        window.lift()
        if bool(window.port) != usb:
            messagebox.showinfo("Monitor", "Close the current monitor before switching targets.",
                                parent=window)
            return
        return window
    port = None
    if usb:
        port = choose_port(app, "Hardware Device Monitor", "Connect to the physical Pico 2.")
        if not port:
            return
    app.monitor = MonitorWindow(app, port)
    return app.monitor


class MonitorWindow(tk.Toplevel):
    """Build and deploy the current program, or operate existing slots."""

    def __init__(self, app, port=None):
        super().__init__(app.root)
        self.app = app
        self.port = port
        self.info = ""
        self.directory = []
        self.pending_install = None
        self.title("Hardware Device Monitor" if port else "Simulated Device Monitor")
        self.transient(app.root)
        self.commands, self.results = queue.Queue(), queue.Queue()
        self.busy = self.closed = self.playing = False
        self.active = self.paused = self.autorun = False
        self.polling = False
        self.decoder = codecs.getincrementaldecoder("utf-8")("replace")
        self.flash = user_directory() / "monitor.flash"
        plan = app.session.plan if app.session else None
        self.oled = 0x3d if not self.port and plan and "--ssd1306=0x3d" in plan.options else 0x3c
        self.source = self.context()
        name = plan.sources[0].stem if plan else "app"
        self.name = tk.StringVar(self, re.sub("[^A-Za-z0-9_-]", "_", name)[:31])
        self.state_text = tk.StringVar(self, "Connecting…")
        self.buttons = {}
        box = ttk.Frame(self, padding=12)
        box.pack(fill="both", expand=True)
        self.ram = tk.BooleanVar(self, bool(port))
        if port:
            self.board_label = ttk.Label(box, text="Physical Pico 2   ·   " + port)
            self.board_label.pack(anchor="w")
            ttk.Checkbutton(box, variable=self.ram,
                            text="Build into RAM only (uncheck to install in flash)").pack(anchor="w")
        else:
            ttk.Label(box, text="Simulated Pico 2   ·   TMP102 at 25 °C   ·   SSD1306 at 0x%02x" %
                      self.oled).pack(anchor="w")
            ttk.Label(box, text=str(self.flash)).pack(anchor="w", pady=(0, 8))
        row = ttk.Frame(box)
        row.pack(fill="x")
        ttk.Label(row, text="Application").pack(side="left")
        self.names = ttk.Combobox(row, textvariable=self.name, width=20)
        self.names.pack(side="left", padx=6)
        self.button(row, "Build & run", lambda: self.build("RUN"))
        if port:
            self.button(row, "Source debug", lambda: app.start("debug"))
        self.table = ttk.Treeview(box, columns=("Application", "Bytes", "Startup", "Status"),
                                  show="headings", height=2, selectmode="browse")
        for column, width in zip(self.table["columns"], (160, 80, 100, 245)):
            self.table.heading(column, text=column)
            self.table.column(column, width=width, anchor="w")
        self.table.pack(fill="x", pady=6)
        self.table.bind("<<TreeviewSelect>>", self.select_slot)
        self.verified = {}
        self.button(row, "Replace…", lambda: self.prepare_install(False))
        if not port:
            self.buttons["Replace…"].pack_forget()
        for actions in (("Run", "Pause", "Continue", "Stop", "Reboot"),
                        ("Verify", "Autorun", "Disable autorun", "Delete")):
            row = ttk.Frame(box)
            row.pack(fill="x", pady=2)
            for label in actions:
                self.button(row, label, lambda label=label: self.action(label))
        self.console = ScrolledText(box, width=78, height=9, wrap="word", state="disabled")
        self.console.pack(fill="both", expand=True, pady=8)
        ttk.Label(box, textvariable=self.state_text, wraplength=660).pack(anchor="w")
        self.advanced = ttk.Frame(box)
        self.expanded = tk.BooleanVar(self, False)
        ttk.Checkbutton(box, text="Advanced · VM instructions and commands",
                        variable=self.expanded, command=self.toggle_advanced).pack(anchor="w")
        row = ttk.Frame(self.advanced)
        row.pack(fill="x")
        self.button(row, "Instruction Debug", lambda: self.action("Debug"))
        self.button(row, "Build & instruction debug", lambda: self.build("DEBUG"))
        for label in ("Step", "Regs"):
            self.button(row, label, lambda name=label: self.action(name))
        row = ttk.Frame(self.advanced)
        row.pack(fill="x", pady=4)
        ttk.Label(row, text="Command").pack(side="left")
        self.entry = ttk.Entry(row)
        self.entry.pack(side="left", expand=True, fill="x", padx=6)
        self.entry.bind("<Return>", self.send)
        self.button(row, "Send", self.send)
        ttk.Label(self.advanced, text="Try STATUS, BREAK 12, REGS or INPUT 410a. Close to disconnect.").pack(anchor="w")
        self.bind("<Destroy>", self.disconnect)
        self.worker = threading.Thread(target=serve, args=(self.commands, self.results, self.flash,
                                                          self.oled, port), daemon=True)
        self.worker.start()
        self.name.trace_add("write", self.controls)
        self.submit("INFO")
        self.after(40, self.poll)

    def toggle_advanced(self):
        if self.advanced.winfo_manager():
            self.advanced.pack_forget()
        else:
            self.advanced.pack(fill="x", pady=4)

    def select_slot(self, event):
        selected = self.table.selection()
        if selected and selected[0] in self.names.cget("values"):
            self.name.set(selected[0])

    def comparison(self, size, checksum):
        """Compare against the selected configuration's last saved build."""
        if not self.source:
            return "Valid · no local build"
        session = self.app.session
        if not session.project:
            session = self.app.single_file(self.app.editors[self.app.tabs.index("current")].buf)
        if not session:
            return "Valid · no local build"
        try:
            image, _ = session.outputs()
            with image.open("rb") as stream:
                data = stream.read(131073)
        except (OSError, ValueError, TypeError):
            return "Valid · build unavailable"
        if len(data) != int(size):
            return "Valid · different size"
        if checksum is None:
            return "Valid · comparison unavailable"
        return "Valid · build matches" if str(fingerprint(data)) == checksum else "Valid · build differs"

    def show_directory(self, verified):
        rows = [line.split() for line in self.directory]
        if verified:
            name, checksum = verified
            for row in rows:
                if row[0] == name:
                    self.verified[name] = self.comparison(row[1], checksum)
                    self.write(name + ": " + self.verified[name] + "\n")
        items = {row[0]: (row[0], row[1], "Automatic" if len(row) > 2 else "Manual",
                          self.verified.get(row[0], "Unchecked")) for row in rows}
        for n in range(len(rows), 2):
            items["#free" + str(n)] = ("Available", "", "", "")
        for key in self.table.get_children():
            if key not in items:
                self.table.delete(key)
        for key, values in items.items():
            if self.table.exists(key):
                self.table.item(key, values=values)
            else:
                self.table.insert("", "end", iid=key, values=values)

    def controls(self, *_):
        """Match the monitor protocol's execution and directory constraints."""
        installed = self.name.get() in self.names.cget("values")
        idle = not self.active
        states = {"Pause": self.playing, "Stop": self.active,
                  "Step": self.paused, "Regs": self.paused, "Continue": self.paused,
                  "Disable autorun": idle and self.autorun}
        for label in ("Run", "Instruction Debug", "Verify", "Autorun", "Delete"):
            states[label] = idle and installed
        states["Source debug"] = (idle and self.source and self.source[2] and
                                  self.source[3] == "Debug" and not self.app.job)
        states["Replace…"] = idle and installed and self.source and self.source[2]
        if self.table.selection() and self.table.selection()[0] != self.name.get():
            self.table.selection_remove(*self.table.selection())
        for label, button in self.buttons.items():
            enabled = not (self.closed or self.busy) and states.get(label, idle or label == "Send")
            button.configure(state="normal" if enabled else "disabled")

    def button(self, row, label, callback):
        button = ttk.Button(row, text=label, command=callback)
        button.pack(side="left", padx=2)
        self.buttons[label] = button

    def write(self, text):
        self.console.configure(state="normal")
        self.console.insert("end", text)
        if self.console.compare("end-1c", ">", "1.0 + 131072 chars"):
            self.console.delete("1.0", "end-1c - 98304 chars")
        if self.console.compare("end", ">", "1000.0"):
            self.console.delete("1.0", "100.0")
        self.console.see("end")
        self.console.configure(state="disabled")

    def disconnect(self, event):
        if event.widget is self:
            self.closed = True
            if self.port and self.app.session and self.app.session.plan and self.app.session.plan.usb:
                self.app.clock.set("Run and Debug use RAM")
            self.commands.put(None)

    def context(self):
        session = self.app.session
        if session and session.plan:
            return session.path, session.plan.sources[0], session.plan.usb, session.plan.build_type

    def refresh_source(self):
        current = self.context()
        if self.source != current:
            self.verified.clear()
            self.show_directory(None)
            self.source = current
            self.name.set(re.sub("[^A-Za-z0-9_-]", "_", current[1].stem)[:31] if current else "")
            self.ram.set(bool(self.port))
            self.state_text.set("Source changed. Review the application name and destination.")
            return True
        return False

    def prepare_install(self, run):
        if self.closed:
            self.state_text.set("Disconnected. Close this window and reconnect before installing.")
            return
        if self.active or self.busy or self.app.job:
            self.state_text.set("Stop the guest or finish the request before installing.")
            return
        self.refresh_source()
        source = self.source
        if not source or not source[2]:
            return

        def review(image):
            self.busy = False
            if self.closed:
                return
            self.controls()
            if not image or source != self.context():
                self.state_text.set("No upload. Check the source and build log.")
                return
            try:
                self.dialog = InstallDialog(self, image.read_bytes(), run)
                self.state_text.set("Review the image before installing.")
            except OSError as exc:
                self.state_text.set(str(exc))

        self.app.start("build")
        if self.app.job:
            self.busy = True
            self.controls()
            self.state_text.set("Building for installation…")
            self.app.job.monitor_done = review

    def build(self, verb):
        if self.closed:
            return
        if self.busy or self.app.job or self.active:
            self.state_text.set("Stop the guest and wait for the current job first.")
            return
        if self.refresh_source():
            return
        if not self.source or (self.port and not self.source[2]):
            self.state_text.set("Open a buildable source and select Pico 2 (Hardware) for USB deployment.")
            return
        name = "-" if self.ram.get() else self.name.get()
        if not self.ram.get() and (not re.fullmatch("[a-zA-Z0-9_-]{1,31}", name) or name == "-"):
            self.state_text.set("Choose a simple application name (1–31 letters, digits, _ or -).")
            return
        plan = self.app.session.plan if self.app.session else None
        if not self.port and plan and "--ssd1306=0x3d" in plan.options and self.oled != 0x3d:
            self.state_text.set("Reopen the monitor to use this project’s OLED address.")
            return
        if not self.port and plan and "--ssd1306" in plan.options and self.oled != 0x3c:
            self.state_text.set("Reopen the monitor to use this project’s OLED address.")
            return
        if name in self.names.cget("values") and not messagebox.askyesno(
                "Replace application?", f"Replace {name} on {self.port or 'simulated flash'} with the build from {self.source[0]}?",
                parent=self):
            return
        if self.context() != self.source:
            self.state_text.set("Source changed. Review deployment before retrying.")
            return
        self.app.start("build")
        if self.app.job:
            self.busy = True
            self.state_text.set("Building " + name + "…")
            source = self.source
            self.app.job.monitor_done = lambda image: self.built(verb, name, image if self.context() == source else None)
        else:
            self.state_text.set("Open a buildable project or source file first.")

    def built(self, verb, name, image):
        if self.closed:
            return
        self.busy = False
        if image:
            self.submit(verb, name, image=image)
        else:
            self.state_text.set("No upload. Check the Studio build log.")

    def action(self, label):
        if label == "Disable autorun":
            self.submit("AUTORUN", "-")
        elif label in ("Run", "Debug", "Verify", "Autorun", "Delete"):
            name = self.name.get()
            if label == "Delete" and not messagebox.askyesno(
                    "Delete application?", "Remove " + name + " from flash?", parent=self):
                return
            if label == "Autorun" and self.autorun and not any(
                    row.split()[0] == name and row.endswith(" autorun") for row in self.directory):
                if not messagebox.askyesno("Change startup?", "Switch automatic startup to " + name + "?", parent=self):
                    return
            self.submit(label.upper(), name)
        else:
            self.submit(label.upper())

    def send(self, event=None):
        fields = self.entry.get().split()
        if fields and not self.busy:
            self.entry.delete(0, "end")
            self.submit(fields[0].upper(), *fields[1:])

    def submit(self, verb, *args, image=None):
        if self.busy:
            self.state_text.set("Waiting for the current request. Try again when it finishes.")
            return
        if not self.closed:
            if image or verb in ("DELETE", "COMMIT"):
                self.verified.clear()
            self.busy = bool(verb)
            if not verb:
                self.polling = True
            self.commands.put((verb, args, image))
            self.controls()

    def poll(self):
        self.refresh_source()
        try:
            result = self.results.get_nowait()
        except queue.Empty:
            if self.playing and not self.busy and not self.polling:
                self.submit("")
        else:
            if self.polling:
                self.polling = False
            else:
                self.busy = False
            if isinstance(result, str):
                self.state_text.set("Request failed. Check the selected application and guest state.")
                self.write("Error: " + result + "\n")
            elif len(result) == 1:
                if self.port and self.port == self.app.usb_port:
                    forget_port(self.app)
                self.write(result[0] + "\n")
                self.state_text.set("Disconnected. See the console above, then close and reopen the monitor.")
                self.closed = True
                for button in self.buttons.values():
                    button.configure(state="disabled")
                return
            else:
                text, status, data, directory, verified = result
                if self.port:
                    if text.startswith("CVM "):
                        self.info = text
                    if self.info:
                        self.board_label.configure(text=f"Physical Pico 2   ·   {processor(self.info)}   ·   {self.port}")
                    self.app.device_snapshot(self.info, directory)
                    if self.app.session and self.app.session.plan and self.app.session.plan.usb:
                        self.app.clock.set("Monitor · " + status.split()[0])
                self.state_text.set(status)
                self.paused = status.startswith(("paused ", "breakpoint "))
                self.active = self.paused or status.startswith("running ")
                self.autorun = any(line.endswith(" autorun") for line in directory)
                self.playing = status.startswith("running ")
                self.directory = directory
                self.show_directory(verified)
                self.names.configure(values=[line.split()[0] for line in directory])
                if text:
                    self.write(text + "\n")
                if data:
                    self.write(self.decoder.decode(data))
        self.controls()
        if self.pending_install is not None and not self.busy:
            run, self.pending_install = self.pending_install, None
            self.prepare_install(run)
        self.after(80, self.poll)

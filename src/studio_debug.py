"""Views of the current cvmdbg snapshot. All evaluation stays in cvmdbg."""
import tkinter as tk
from tkinter import simpledialog, ttk


class Inspector:
    def __init__(self, app, menu):
        self.app = app
        self.running = self.expired = False
        self.boxes = {}
        for key, title in [('frame', 'Stack'), ('point', 'Breakpoints'), ('probe', 'Watches')]:
            box = tk.Listbox(app.logs, font=app.mono, bg=app.theme['panel'],
                             fg=app.theme['text'], height=5, exportselection=False)
            app.logs.add(box, text=title)
            self.boxes[key] = box
        self.boxes['point'].bind('<space>', self.toggle_enabled)
        self.boxes['frame'].bind('<Double-1>', self.frame)
        app.values.bind('<Double-1>', self.assign)
        app.values.bind('<Return>', self.assign)
        app.values.bind('<Control-w>', self.watch_local)
        self.boxes['frame'].bind('<Return>', self.frame)
        debug = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label='Debug', menu=debug)
        app.menus['Debug'] = debug
        keys = app.prefs['keys']

        def action(label, fn, key=''):
            debug.add_command(label=label, command=fn, accelerator=key)

        action('Start debugging', app.buttons['Debug'].invoke, keys['Debug'])
        action('Debug Pico 2 over USB…', self.usb_debug)
        action('Continue', app.buttons['Continue'].invoke, keys['Run'])
        action('Pause', self.pause)
        action('Restart', lambda: app.send('restart'), 'Ctrl+Shift+F5')
        action('Stop', app.stop, keys['Stop'])
        debug.add_separator()
        action('Step over', app.buttons['Next'].invoke, keys['Next'])
        action('Step into', app.buttons['Step'].invoke, keys['Step'])
        action('Step out', lambda: app.send('finish'), 'Shift+F11')
        action('Step instruction', lambda: app.send('si'))
        action('Run to cursor', lambda: self.location('until'), 'Ctrl+F10')
        action('Return to current instruction', lambda: app.send('frame 0'))
        debug.add_separator()
        action('Toggle breakpoint', app.breakpoints, '' if 'F9' in keys.values() else 'F9')
        action('Conditional breakpoint…', lambda: self.location('break'))
        action('Clear all breakpoints', lambda: app.breakpoints(True))
        debug.add_separator()
        watches = tk.Menu(debug, tearoff=False)
        debug.add_cascade(label='Watches', menu=watches)
        for name, fn in [('Watch selected local', self.watch_local),
                         ('Add expression…', lambda: self.ask('observe', 'Expression')),
                         ('Add fixed-point watch…', self.fixed_watch),
                         ('Watch writes…', lambda: self.ask('addwatch', 'Object')),
                         ('Clear expressions', lambda: app.send('unobserve'))]:
            watches.add_command(label=name, command=fn)
        action('Set value…', self.assign)
        debug.add_separator()
        action('Memory…', lambda: self.ask('mem', 'Offset and byte count', '0 32'))
        for name, command in [('Registers', 'regs'), ('Disassemble', 'disasm'), ('Globals', 'globals')]:
            action(name, lambda cmd=command: app.send(cmd))

    def usb_debug(self):
        """Ordinary Debug stays local. Never connect to a remembered port."""
        app = self.app
        panel = getattr(app, 'monitor', None)
        if panel and panel.winfo_exists():
            panel.lift()
            app.status.set('Close the monitor window before source debugging.')
            panel.state_text.set('Close this window, then choose Debug → Debug Pico 2 over USB.')
            return
        if not app.session or not app.session.plan or app.session.plan.options[1] != 'sim-pico2':
            app.status.set('Choose Build → Target → Pico 2 for USB debugging.')
            return
        port = simpledialog.askstring('Debug Pico 2 over USB',
            'Upload to RAM and debug on the physical Pico 2.\nSerial port (e.g. /dev/ttyACM0 or COM4)',
            parent=app.root)
        if port and port.strip():
            app.start('debug', port=port.strip())

    def clear(self):
        for box in self.boxes.values():
            box.delete(0, 'end')

    def toggle_enabled(self, event):
        selection = event.widget.curselection()
        if self.app.ready and selection:
            identifier, state = event.widget.get(selection[0]).split()[:2]
            command = 'disable' if state == 'enabled' else 'enable'
            self.app.send(command + ' ' + identifier.lstrip('#'))
        return 'break'

    def frame(self, event):
        selection = event.widget.curselection()
        if selection:
            self.app.send('frame %d' % selection[0])

    def watch_local(self, event=None):
        box = self.app.values
        if self.app.ready and box.curselection():
            name = box.get(box.curselection()[0]).split(' = ')[0].split()[-1]
            self.app.logs.select(self.boxes['probe'])
            self.app.send('observe ' + name)
        return 'break'

    def assign(self, event=None):
        name = ''
        if event and event.widget.curselection():
            name = event.widget.get(event.widget.curselection()[0]).split(' = ')[0].split()[-1]
        self.ask('set', 'Object = expression', name + ' = ')

    def ask(self, command, title, initial=''):
        if self.app.ready:
            arg = simpledialog.askstring('Debugger', title, initialvalue=initial, parent=self.app.root)
            if arg:
                self.app.send(command + ' ' + arg)

    def fixed_watch(self):
        if not self.app.ready:
            return
        expr = simpledialog.askstring('Fixed-point watch', 'Integer expression',
                                      parent=self.app.root)
        if not expr or not expr.strip():
            return
        bits = simpledialog.askinteger('Fixed-point watch', 'Fractional bits (0–31)',
                                       initialvalue=16, minvalue=0, maxvalue=31,
                                       parent=self.app.root)
        if bits is not None:
            self.app.logs.select(self.boxes['probe'])
            self.app.send(f'observeq {bits} {expr.strip()}')

    def location(self, command):
        if self.app.ready and self.app.editors:
            editor = self.app.editors[self.app.session.active]
            line = editor.text.index('insert').split('.')[0]
            sites = self.app.job.sites.get((editor.buf.path, int(line)), {})
            if len(sites) != 1:
                self.app.status.set('Choose an unambiguous executable line')
                return
            pc = next(iter(sites.values()))
            target = 'break ' + pc if command == 'break' else 'until @' + pc
            if command == 'break':
                self.ask(target + ' if', 'Stop when expression is true')
            else:
                self.app.send(target)

    def resume(self):
        if self.app.ready:
            self.running = True
            self.expired = False
            self.app.send('c 1024' if self.app.job.port else 'c 250000')

    def pause(self):
        self.running = False

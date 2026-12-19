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
        self.boxes['frame'].bind('<Double-1>', self.frame)
        app.values.bind('<Double-1>', self.assign)
        app.values.bind('<Return>', self.assign)
        app.values.bind('<Control-w>', self.watch_local)
        self.boxes['frame'].bind('<Return>', self.frame)
        debug = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label='Debug', menu=debug)
        for name, action in [('Start debugging', 'Debug'), ('Continue', 'Continue'),
                             ('Stop', 'Stop'), ('Step over', 'Next'), ('Step into', 'Step')]:
            debug.add_command(label=name, accelerator=app.prefs['keys'].get(action, ''),
                              command=app.buttons[action].invoke)
        debug.add_separator()
        debug.add_command(label='Watch selected local', command=self.watch_local)
        for name, fn in [('Pause', self.pause), ('Run to cursor', lambda: self.location('until')),
                         ('Conditional breakpoint…', lambda: self.location('break')),
                         ('Add expression…', lambda: self.ask('observe', 'Expression')),
                         ('Add fixed-point watch…', self.fixed_watch),
                         ('Watch writes…', lambda: self.ask('addwatch', 'Object')),
                         ('Set value…', self.assign),
                         ('Memory…', lambda: self.ask('mem', 'Offset and byte count', '0 32'))]:
            debug.add_command(label=name, command=fn)
        for name, command in [('Step out', 'finish'), ('Step instruction', 'si'),
                              ('Restart', 'restart'), ('Clear expressions', 'unobserve'),
                              ('Registers', 'regs'), ('Disassemble', 'disasm'), ('Globals', 'globals')]:
            debug.add_command(label=name, command=lambda cmd=command: app.send(cmd))
        self.tab = None
        app.logs.bind('<<NotebookTabChanged>>', self.selected)

    def selected(self, event):
        self.tab = next((key for key, box in self.boxes.items()
                         if str(box) == self.app.logs.select()), None)

    def clear(self):
        for box in self.boxes.values():
            box.delete(0, 'end')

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
        if self.app.ready:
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
            self.app.send('c 250000')

    def pause(self):
        self.running = False

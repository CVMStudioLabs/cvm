#!/usr/bin/env python3
"""CVM Studio desktop editor for local simulator projects."""
import argparse
from pathlib import Path
import queue
import re
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk
from tkinter import font as tkfont

from studio_session import EXAMPLES, Session, create, decode

NAVY, INK, MUTED = '#14273c', '#21354a', '#586f85'
TEAL, MINT, LIGHT = '#006f69', '#7ee4cb', '#edf3f7'
WHITE, BORDER, RED = '#ffffff', '#d6e1e9', '#ba3548'
TOKENS = re.compile(
    r'(?P<comment>/\*[\s\S]*?\*/|//[^\n]*)|(?P<string>"(?:[^"\\]|\\.)*"|'
    r"'(?:[^'\\]|\\.)*')|(?P<include>#[ \t]*\w+)|"
    r'(?P<keyword>\b(?:auto|break|case|char|const|continue|default|do|double|else|'
    r'enum|extern|float|for|goto|if|int|long|register|return|short|signed|sizeof|'
    r'static|struct|switch|typedef|union|unsigned|void|volatile|while)\b)|'
    r'(?P<number>\b(?:0x[\da-fA-F]+|\d+)[uUlL]*\b)')


class Job:
    """One build and optional guest. Only the Tk thread touches widgets."""
    def __init__(self, session, action, messages):
        self.session, self.action, self.messages = session, action, messages
        self.cancelled = threading.Event()
        self.child = None

    def stop(self):
        self.cancelled.set()
        if self.child and self.child.poll() is None:
            self.child.kill()

    def run(self, command, **kwargs):
        if self.cancelled.is_set():
            raise InterruptedError()
        if '--budget' not in command:
            return subprocess.run(command, **kwargs)
        with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE) as child:
            self.child = child
            if self.cancelled.is_set():
                self.stop()
            out, err = child.communicate()
            return subprocess.CompletedProcess(command, child.returncode, out, err)

    def guest_output(self, stream):
        while True:
            chunk = stream.read1(8192)
            if not chunk:
                return
            self.messages.put(('guest', decode(chunk)))

    def debug(self, command):
        with subprocess.Popen([command[0], '--studio', *command[2:]], stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
            self.child = child
            if self.cancelled.is_set():
                self.stop()
            reader = threading.Thread(target=self.guest_output, args=(child.stdout,))
            reader.start()
            for raw in child.stderr:
                line = decode(raw).rstrip('\r\n')
                if line.startswith('\x1e'):
                    key, _, value = line[1:].partition(' ')
                    self.messages.put((key, value))
                else:
                    self.messages.put(('debug', line + '\n'))
            reader.join()
            return child.wait(), b''

    def work(self):
        try:
            status = self.session.execute(self.action, self.debug, self.run)
        except Exception as error:
            status = 'Action failed: ' + str(error)
        self.messages.put(('done', 'Stopped' if self.cancelled.is_set() else status))


class Editor:
    def __init__(self, app, buf):
        self.app, self.buf = app, buf
        self.frame = ttk.Frame(app.tabs)
        self.gutter = tk.Canvas(self.frame, width=55, bg='#f4f7fa', highlightthickness=0)
        self.gutter.pack(side='left', fill='y')
        bar = ttk.Scrollbar(self.frame)
        bar.pack(side='right', fill='y')
        self.text = t = tk.Text(self.frame, undo=True, maxundo=200, wrap='none',
                                relief='flat', padx=10, pady=6, width=42, height=12,
                                bg=WHITE, fg=INK, insertbackground=TEAL, font=app.mono,
                                selectbackground='#b4dfe9', selectforeground=INK,
                                tabs=(app.mono.measure('    '),))
        horizontal = ttk.Scrollbar(self.frame, orient='horizontal', command=t.xview)
        horizontal.pack(side='bottom', fill='x')
        t.configure(xscrollcommand=horizontal.set)
        t.pack(fill='both', expand=True)
        bar.configure(command=t.yview)
        t.configure(yscrollcommand=lambda a, b: (bar.set(a, b), self.lines()))
        for tag, color in [('keyword', '#6839ac'), ('string', '#99600b'),
                           ('comment', '#4a806b'), ('number', '#1258ba'),
                           ('include', '#a03061')]:
            t.tag_configure(tag, foreground=color)
        t.tag_configure('current', background='#cef4e9')
        t.tag_configure('error', background='#ffdfe2')
        t.tag_raise('sel')
        t.insert('1.0', buf.text)
        t.mark_set('insert', '1.0')
        t.edit_reset()
        t.edit_modified(False)
        self.pending = None
        self.points = set()
        self.highlight()
        t.bind('<<Modified>>', self.changed)
        t.bind('<Configure>', self.lines)
        t.bind('<Tab>', self.indent)
        t.bind('<Return>', self.newline)
        self.gutter.bind('<Button-1>', self.toggle)
        app.tabs.add(self.frame, text=buf.path.name)

    def newline(self, event):
        if not self.app.job:
            if self.text.tag_ranges('sel'):
                self.text.delete('sel.first', 'sel.last')
            line = self.text.get('insert linestart', 'insert')
            spaces = re.match(r'[ \t]*', line).group()
            self.text.insert('insert', '\n' + spaces + ('  ' if line.rstrip().endswith('{') else ''))
            self.text.see('insert')
        return 'break'

    def indent(self, event):
        if not self.app.job:
            self.text.insert('insert', '  ')
        return 'break'

    def lines(self, event=None):
        t, canvas = self.text, self.gutter
        canvas.delete('all')
        n = int(t.index('@0,0').split('.')[0])
        while True:
            info = t.dlineinfo('%d.0' % n)
            if not info:
                break
            y = info[1] + info[3] // 2
            canvas.create_text(46, y, anchor='e', fill=MUTED, text=str(n), font=self.app.mono)
            if n in self.points:
                canvas.create_oval(4, y-5, 14, y+5, fill=RED, outline='')
            n += 1

    def toggle(self, event):
        if self.app.job:
            self.app.status.set('Stop before changing gutter breakpoints')
            return
        line = int(self.text.index('@0,%d' % event.y).split('.')[0])
        self.points.symmetric_difference_update({line})
        self.lines()
        self.app.status.set('Breakpoints apply on Debug')

    def highlight(self):
        self.pending = None
        for tag in TOKENS.groupindex:
            self.text.tag_remove(tag, '1.0', 'end')
        for match in TOKENS.finditer(self.buf.text):
            self.text.tag_add(match.lastgroup, '1.0+%dc' % match.start(),
                              '1.0+%dc' % match.end())

    def changed(self, event):
        t = self.text
        if not t.edit_modified():
            return
        t.edit_modified(False)
        self.buf.text = t.get('1.0', 'end-1c')
        self.app.labels()
        self.app.session.issues = []
        self.app.clear_marks()
        self.app.status.set('Edited   /   Build, Run and Debug save all files')
        if self.pending:
            t.after_cancel(self.pending)
        self.pending = t.after(120, self.highlight)


class Desktop:
    def __init__(self, root):
        self.root = root
        self.session = self.job = None
        self.editors = []
        self.messages = queue.Queue(maxsize=256)
        self.closing = self.ready = False
        self.locals = []
        self.status = tk.StringVar(value='Choose an example or open a project')
        self.board = tk.StringVar(value='Local simulator')
        self.clock = tk.StringVar(value='Waiting for a session')
        self.project = tk.StringVar(value='No project open')
        self.temp = tk.StringVar(value='23')
        self.mono = tkfont.nametofont('TkFixedFont').copy()
        self.mono.configure(size=11)
        root.title('CVM Studio')
        root.geometry('%dx%d' % (min(1150, root.winfo_screenwidth()-30),
                                 min(750, root.winfo_screenheight()-80)))
        root.minsize(850, 560)
        root.configure(bg=BORDER)
        root.protocol('WM_DELETE_WINDOW', self.close)
        style = ttk.Style()
        style.theme_use('clam')
        style.configure('.', background=WHITE, foreground=INK)
        style.configure('TButton', padding=(9, 6), relief='flat', background=LIGHT)
        style.map('TButton', background=[('active', '#d9e7f2')])
        style.configure('Run.TButton', foreground=WHITE, background=TEAL)
        style.map('Run.TButton', background=[('active', '#005852')])
        style.configure('TNotebook', borderwidth=0, background=LIGHT)
        style.configure('TNotebook.Tab', padding=(12, 6), background=LIGHT)
        style.map('TNotebook.Tab', background=[('selected', WHITE)],
                  foreground=[('selected', TEAL)])
        top = tk.Frame(root, bg=NAVY)
        top.pack(fill='x')
        tk.Label(top, text='CVM  /  STUDIO', font=('TkDefaultFont', 13, 'bold'),
                 fg=MINT, bg=NAVY, padx=17, pady=11).pack(side='left')
        tk.Label(top, textvariable=self.project, fg=WHITE, bg=NAVY).pack(side='left', padx=12)
        tk.Label(top, textvariable=self.board, fg=MINT, bg=NAVY).pack(side='right', padx=16)
        tools = ttk.Frame(root, padding=(9, 8))
        tools.pack(fill='x')
        self.buttons = {}
        for name, callback in [('Open', self.open), ('Save', self.save),
                               ('Build', lambda: self.start('build')),
                               ('Run', lambda: self.start('run')),
                               ('Debug', lambda: self.start('debug')),
                               ('Continue', lambda: self.send('c')),
                               ('Step', lambda: self.send('step')),
                               ('Next', lambda: self.send('next')), ('Stop', self.stop)]:
            button = ttk.Button(tools, text=name, width=len(name)+2, command=callback,
                                style='Run.TButton' if name == 'Run' else 'TButton')
            button.pack(side='left', padx=2)
            self.buttons[name] = button
        tk.Label(root, textvariable=self.status, anchor='w', bg=NAVY, fg=WHITE,
                 padx=12, pady=5).pack(side='bottom', fill='x')
        side = ttk.Frame(root, padding=12)
        side.pack(side='left', fill='y', pady=1)
        self.heading(side, 'PROJECT FILES')
        self.files = tk.Listbox(side, width=16, height=4, relief='flat', fg=INK,
                                selectbackground=TEAL, activestyle='none', exportselection=False)
        self.files.pack(fill='x', pady=(0, 15))
        self.files.bind('<<ListboxSelect>>', self.switch_file)
        self.heading(side, 'EXAMPLES')
        for name in EXAMPLES:
            ttk.Button(side, text=name, command=lambda n=name: self.example(n)).pack(
                fill='x', pady=1)
        self.simulator()
        center = ttk.Panedwindow(root, orient='vertical')
        center.pack(fill='both', expand=True, padx=1, pady=1)
        self.tabs = ttk.Notebook(center)
        center.add(self.tabs, weight=4)
        self.tabs.bind('<<NotebookTabChanged>>', self.tab_changed)
        self.welcome = ttk.Frame(self.tabs, padding=18)
        ttk.Label(self.welcome, text='Start with a virtual Feather', foreground=TEAL,
                  font=('TkDefaultFont', 16, 'bold')).pack(anchor='w', pady=(22, 8))
        ttk.Label(self.welcome, text='Choose an example on the left to create a working copy.\n'
                  'Use Open to load an existing project JSON file.').pack(anchor='w')
        ttk.Button(self.welcome, text='Open weather example', style='Run.TButton',
                   command=lambda: self.example('weather')).pack(anchor='w', pady=18)
        ttk.Label(self.welcome, text='F5   Run      F6   Debug      F10   Next      F11   Step\n'
                  'Click a line number to set a breakpoint before Debug.', foreground=MUTED
                  ).pack(anchor='w', pady=8)
        self.tabs.add(self.welcome, text='Welcome')
        lower = ttk.Frame(center)
        center.add(lower, weight=1)
        self.entry = ttk.Entry(lower)
        self.entry.bind('<Return>', self.command)
        self.entry.pack(side='bottom', fill='x', padx=5, pady=4)
        self.logs = ttk.Notebook(lower)
        self.logs.pack(fill='both', expand=True)
        self.views = {}
        for name in ('Console', 'Build', 'Debugger'):
            view = tk.Text(self.logs, height=8, width=40, state='disabled', wrap='word',
                           bg='#192e42', fg='#dcf3fa', relief='flat', font=self.mono,
                           padx=10, pady=6)
            self.logs.add(view, text=name)
            self.views[name] = view
        self.views['Build'].bind('<Double-1>', self.next_error)
        for key, name in [('F5', 'Run'), ('F6', 'Debug'), ('F10', 'Next'), ('F11', 'Step'),
                          ('Escape', 'Stop'), ('F7', 'Build')]:
            root.bind('<%s>' % key, lambda e, n=name: self.buttons[n].invoke())
        mod = 'Command' if sys.platform == 'darwin' else 'Control'
        root.bind('<%s-s>' % mod, lambda e: self.buttons['Save'].invoke())
        root.bind('<%s-o>' % mod, lambda e: self.buttons['Open'].invoke())
        root.bind('<F8>', self.next_error)
        root.bind('<%s-f>' % mod, self.find)
        root.bind('<%s-g>' % mod, self.goto)
        self.search = ''
        menu = tk.Menu(root)
        root.configure(menu=menu)
        for group, items in [('File', [('New project…', self.new), ('Open…', self.open),
                                       ('Save all', self.buttons['Save'].invoke),
                                       ('Quit', self.close)]),
                             ('Edit', [('Undo', lambda: self.edit('Undo')),
                                       ('Redo', lambda: self.edit('Redo')),
                                       ('Find…', self.find), ('Go to line…', self.goto)]),
                             ('Project', [('Build  F7', self.buttons['Build'].invoke),
                                          ('Next diagnostic  F8', self.next_error),
                                          ('Run  F5', self.buttons['Run'].invoke),
                                          ('Debug  F6', self.buttons['Debug'].invoke),
                                          ('Stop  Esc', self.stop)])]:
            sub = tk.Menu(menu, tearoff=False)
            menu.add_cascade(label=group, menu=sub)
            for label, action in items:
                sub.add_command(label=label, command=action)
        examples = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label='Examples', menu=examples)
        for name, (description, _) in EXAMPLES.items():
            examples.add_command(label=name + '    ' + description,
                                 command=lambda n=name: self.example(n))
        self.controls()
        root.after(30, self.poll)

    @staticmethod
    def heading(parent, text):
        ttk.Label(parent, text=text, foreground=MUTED, font=('TkDefaultFont', 9, 'bold')
                  ).pack(anchor='w', pady=(5, 9))

    def simulator(self):
        panel = ttk.Frame(self.root, padding=12)
        panel.pack(side='right', fill='y', pady=1)
        self.heading(panel, 'SIMULATOR')
        ttk.Label(panel, textvariable=self.clock).pack(anchor='w')
        self.led = tk.Label(panel, text='●', foreground=MUTED, background=WHITE)
        self.led.place(relx=1.0, y=0, anchor='ne')
        self.devices = ttk.Label(panel, foreground=TEAL)
        self.devices.pack(anchor='w', pady=5)
        self.oled = tk.Canvas(panel, width=256, height=128, bg='#0b1a2a',
                              highlightthickness=0)
        self.oled.pack(pady=6)
        self.pixels(b'')
        row = ttk.Frame(panel)
        row.pack(fill='x', pady=5)
        ttk.Label(row, text='Temp °C').pack(side='left')
        self.spin = ttk.Spinbox(row, from_=-64, to=127, width=5, textvariable=self.temp)
        self.spin.pack(side='left', padx=6)
        self.apply = ttk.Button(row, text='Apply', width=6, command=self.temperature)
        self.apply.pack(side='left')
        self.event = ttk.Button(panel, text='Inject event   1 / 2 / 65',
                                command=lambda: self.send('event 1 2 65'))
        self.event.pack(fill='x', pady=4)
        self.heading(panel, 'LOCALS  /  ARGUMENTS')
        self.values = tk.Listbox(panel, width=24, height=5, font=self.mono, bg=LIGHT,
                                 fg=INK, relief='flat')
        self.values.pack(fill='both', expand=True)

    def pixels(self, data):
        self.oled.delete('all')
        if not data:
            self.oled.create_text(128, 64, text='OLED   /   No frame', fill='#8eabc3')
            return
        # One Tk image update preserves all 128 by 64 visible pixels.
        frame = tk.PhotoImage(data=b'P5\n128 64\n255\n' + bytes(
            255 if byte & (128 >> i) else 0 for byte in data for i in range(8)),
            format='PPM')
        self.frame = frame.zoom(2)
        self.oled.create_image(0, 0, anchor='nw', image=self.frame)

    def controls(self):
        idle = self.job is None
        for name, button in self.buttons.items():
            enabled = idle and (name == 'Open' or bool(self.session))
            if name in ('Continue', 'Next', 'Step'):
                enabled = self.ready
            elif name == 'Stop':
                enabled = not idle
            button.configure(state='normal' if enabled else 'disabled')
        for widget in (self.spin, self.apply):
            widget.configure(state='normal' if self.ready and
                             'emc2101' in self.session.plan.devices else 'disabled')
        for widget in (self.entry, self.event):
            widget.configure(state='normal' if self.ready else 'disabled')

    def confirm(self):
        if self.job:
            self.status.set('Stop the active session first')
            return False
        if not any(e.buf.dirty for e in self.editors):
            return True
        choice = messagebox.askyesnocancel('CVM Studio', 'Save changes before continuing?')
        return choice is False or (choice is True and self.save())

    def new(self):
        if self.job:
            return
        name = filedialog.asksaveasfilename(title='Choose a new project directory',
                                            initialfile='hello')
        if name:
            try:
                self.load(create('hello', Path(name)))
            except OSError as error:
                messagebox.showerror('Cannot create project', str(error))

    def edit(self, action):
        if self.editors and not self.job:
            self.editors[self.tabs.index('current')].text.event_generate('<<%s>>' % action)

    def find(self, event=None):
        if self.editors:
            t = self.editors[self.tabs.index('current')].text
            term = simpledialog.askstring('Find', 'Search text', initialvalue=self.search)
            if term:
                self.search = term
                start = t.search(term, 'insert+1c', 'end') or t.search(term, '1.0', 'end')
                if start:
                    t.tag_remove('sel', '1.0', 'end')
                    t.tag_add('sel', start, '%s+%dc' % (start, len(term)))
                    t.mark_set('insert', start)
                    t.see(start)
                    t.focus_set()
                else:
                    self.status.set('No match for ' + term)
        return 'break'

    def goto(self, event=None):
        if self.editors:
            t = self.editors[self.tabs.index('current')].text
            line = simpledialog.askinteger('Go to line', 'Line number', minvalue=1,
                                           maxvalue=int(t.index('end-1c').split('.')[0]))
            if line:
                t.mark_set('insert', '%d.0' % line)
                t.see('insert')
                t.focus_set()
        return 'break'

    def open(self):
        name = filedialog.askopenfilename(filetypes=[('CVM project', '*.json')])
        if name:
            self.load(Path(name))

    def example(self, name):
        if self.job:
            self.status.set('Stop the session to change projects')
            return
        folder = Path.home()/'CVM'/name
        path = folder/'project.json'
        try:
            self.load(path if path.exists() else create(name, folder))
        except OSError as error:
            messagebox.showerror('Example', str(error))

    def load(self, path):
        if not self.confirm():
            return
        try:
            session = Session(path)
        except (OSError, ValueError, TypeError, RecursionError) as error:
            messagebox.showerror('Cannot open project', str(error))
            return
        for editor in self.editors:
            if editor.pending:
                editor.text.after_cancel(editor.pending)
            editor.frame.destroy()
        if str(self.welcome) in self.tabs.tabs():
            self.tabs.forget(self.welcome)
        self.session = session
        self.editors = [Editor(self, buf) for buf in session.buffers]
        self.files.delete(0, 'end')
        for buf in session.buffers:
            self.files.insert('end', buf.path.name)
        self.tabs.select(0)
        self.board.set('SIM   /   ' + session.plan.options[1])
        self.project.set(session.path.parent.name)
        self.devices.configure(text='  +  '.join(session.plan.devices) or 'Board only')
        self.reset()
        self.status.set(str(session.path))
        self.controls()

    def switch_file(self, event):
        if self.files.curselection():
            self.tabs.select(self.files.curselection()[0])

    def tab_changed(self, event):
        if self.editors and self.tabs.select():
            self.files.selection_clear(0, 'end')
            self.files.selection_set(self.tabs.index('current'))

    def labels(self):
        for editor in self.editors:
            self.tabs.tab(editor.frame, text=editor.buf.path.name + (' *' if editor.buf.dirty else ''))

    def save(self):
        try:
            self.session.save()
            self.labels()
            self.status.set('Saved all files')
            return True
        except (OSError, ValueError) as error:
            messagebox.showerror('Cannot save project', str(error))
            return False

    def log(self, name, text, clear=False):
        view = self.views[name]
        view.configure(state='normal')
        if clear:
            view.delete('1.0', 'end')
        view.insert('end', text)
        if view.compare('end-1c', '>', '1.0+131072c'):
            view.delete('1.0', 'end-131073c')
        if int(view.index('end').split('.')[0]) > 2000:
            view.delete('1.0', 'end-1800lines')
        view.see('end')
        view.configure(state='disabled')

    def reset(self):
        self.clear_marks()
        for name in self.views:
            self.log(name, '', True)
        self.values.delete(0, 'end')
        self.clock.set('Waiting for a session')
        self.led.configure(text='●', foreground=MUTED)
        self.temp.set('23')
        self.pixels(b'')

    def clear_marks(self):
        for editor in self.editors:
            for tag in ('current', 'error'):
                editor.text.tag_remove(tag, '1.0', 'end')

    def locate(self, path, line, col=1, tag='current'):
        self.clear_marks()
        for editor in self.editors:
            if path == editor.buf.path and line:
                self.tabs.select(editor.frame)
                pos = '%d.%d' % (line, col-1)
                editor.text.tag_add(tag, '%d.0' % line, '%d.end+1c' % line)
                editor.text.mark_set('insert', pos)
                editor.text.see(pos)
                break

    def next_error(self, event=None):
        if self.session and not self.job and self.session.issues:
            self.status.set(self.session.jump())
            issue = self.session.issues[self.session.issue]
            self.locate(issue.path, issue.row, issue.col, 'error')

    def start(self, action):
        if self.job or not self.session:
            return
        self.reset()
        self.logs.select(self.views['Build'])
        self.status.set('Building and verifying…')
        self.pending = []
        for editor in self.editors:
            editor.text.configure(state='disabled')
            for line in sorted(editor.points):
                self.pending.append('break %s:%d' % (editor.buf.path.name, line))
        self.job = Job(self.session, action, self.messages)
        self.controls()
        threading.Thread(target=self.job.work, daemon=True).start()

    def stop(self):
        if self.job:
            self.ready = False
            self.controls()
            self.status.set('Stopping…')
            self.job.stop()

    def temperature(self):
        try:
            value = int(self.temp.get())
            if -64 <= value <= 127:
                self.send('control 0x4c temperature %d' % value)
                return
        except ValueError:
            pass
        self.status.set('Enter a temperature from -64 to 127 °C')

    def command(self, event):
        command = self.entry.get().strip()
        self.entry.delete(0, 'end')
        if command:
            self.send(command)

    def send(self, command):
        if not self.ready:
            return
        if len(command.encode()) > 253 or '\n' in command or '\r' in command:
            self.status.set('Command must be one line, at most 253 bytes')
            return
        self.entry.delete(0, 'end')
        self.ready = False
        self.controls()
        self.log('Debugger', '> ' + command + '\n')
        self.status.set('Debugger   /   ' + command)
        try:
            self.job.child.stdin.write((command + '\n').encode())
            self.job.child.stdin.flush()
        except OSError:
            self.stop()

    def poll(self):
        for _ in range(64):
            try:
                key, value = self.messages.get_nowait()
            except queue.Empty:
                break
            if key == 'done':
                self.finish(value)
                if self.closing:
                    self.closing = False
                    if self.confirm():
                        self.root.destroy()
                        return
            elif self.job.cancelled.is_set():
                continue
            elif key == 'guest':
                self.log('Console', value)
            elif key == 'debug':
                self.log('Debugger', value)
            elif key == 'at':
                pc, row, path = value.split(' ', 2)
                self.pc = pc
                self.locals = []
                self.locate(Path(path), int(row))
            elif key == 'local':
                self.locals.append(value)
            elif key == 'temperature':
                self.temp.set(value)
            elif key == 'oled':
                self.pixels(bytes.fromhex(value))
            elif key == 'led':
                self.led.configure(text='● LED ' + value,
                                   foreground=RED if value == 'on' else MUTED)
            elif key == 'board':
                ms, pending, gpio = value.split()
                self.clock.set('%s ms   ·   %s events   ·   GPIO %s' % (ms, pending, gpio))
            elif key == 'ready' and not self.job.cancelled.is_set():
                self.ready = True
                self.labels()
                self.values.delete(0, 'end')
                for local in self.locals:
                    self.values.insert('end', local)
                self.status.set('%s   /   PC %s   /   Enter a debugger command below' %
                                (value.capitalize(), self.pc))
                self.log('Build', self.session.build, True)
                self.logs.select(self.views['Debugger'])
                self.controls()
                if self.pending:
                    self.send(self.pending.pop(0))
                else:
                    self.entry.focus_set()
        self.root.after(30, self.poll)

    def finish(self, status):
        action = self.job.action
        self.job = None
        self.ready = False
        for editor in self.editors:
            editor.text.configure(state='normal')
        self.labels()
        self.clear_marks()
        self.controls()
        self.status.set(status)
        s = self.session
        self.log('Build', s.build, True)
        if status == 'Build failed':
            self.logs.select(self.views['Build'])
            self.next_error()
        elif action == 'run' and s.resources:
            self.log('Console', s.console)
            self.log('Build', s.runtime)
            self.logs.select(self.views['Build' if s.runtime else 'Console'])
            self.pixels(s.pixels)
            self.clock.set('Image   /   ' + s.resources['checksum'])
        elif action == 'debug' and s.resources:
            self.logs.select(self.views['Debugger' if status.startswith('Action failed') else 'Console'])

    def close(self):
        if self.job:
            self.closing = True
            self.stop()
        elif self.confirm():
            self.root.destroy()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('project', nargs='?', type=Path)
    args = parser.parse_args()
    root = tk.Tk()
    app = Desktop(root)
    if args.project:
        app.load(args.project)
    root.mainloop()


if __name__ == '__main__':
    main()

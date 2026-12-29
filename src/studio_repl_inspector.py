"""Interactive source and locals views. All VM queries run on the prompt worker."""
import tkinter as tk
from tkinter import ttk


class Inspector:
    def __init__(self, panel, toolbar):
        self.panel = panel
        self.buttons = {}
        for label, command in [('Debug next', ':debug'), ('Step into', ':step'),
                               ('Step over', ':next'), ('Continue', ':continue')]:
            button = ttk.Button(toolbar, text=label, width=-1, command=lambda c=command: self.send(c))
            button.pack(side='left', padx=1)
            self.buttons[command] = button
        self.toggle = ttk.Button(toolbar, text='Source & locals', width=-1, command=self.visibility)
        self.toggle.pack(side='left', padx=2)
        self.frame = ttk.Frame(panel)
        ttk.Label(self.frame, text='Click a line to toggle a breakpoint').pack(anchor='w')
        self.locals = tk.StringVar()
        ttk.Label(self.frame, textvariable=self.locals, justify='left', wraplength=275).pack(
            side='bottom', anchor='w')
        theme = panel.app.theme
        self.lines = tk.Listbox(self.frame, width=32, height=4, font=panel.app.mono,
                                exportselection=False, bg=theme['panel'], fg=theme['text'],
                                selectbackground=theme['selection'], selectforeground=theme['text'])
        scroll = ttk.Scrollbar(self.frame, command=self.lines.yview)
        self.lines.configure(yscrollcommand=scroll.set)
        scroll.pack(side='right', fill='y')
        self.lines.pack(fill='both', expand=True)
        self.lines.bind('<ButtonRelease-1>', self.clicked)
        self.lines.bind('<Return>', self.clicked)
        self.refresh()

    def visibility(self):
        if self.frame.winfo_manager():
            self.frame.pack_forget()
        else:
            self.show()

    def show(self):
        if not self.frame.winfo_manager():
            self.frame.pack(side='right', fill='y', before=self.panel.output_scroll)

    def send(self, command):
        panel = self.panel
        if panel.busy:
            return
        port = None
        if not panel.session and panel.target.get() == 'Pico 2 (Hardware)':
            port = panel.hardware_port()
            if not port:
                return
        panel.write('>>> ' + command + '\n')
        panel.start_request(command, port)

    def clicked(self, event):
        if self.panel.busy or not self.lines.curselection():
            return
        index = self.lines.curselection()[0]
        cell, row = site = self.sites[index]
        self.send(':break' if site == self.panel.session.break_at else f':break {cell}:{row}')

    def controls(self):
        session = self.panel.session
        paused = bool(session and session.paused)
        for command, button in self.buttons.items():
            enabled = not self.panel.busy and (not paused if command == ':debug' else paused)
            button.configure(state='normal' if enabled else 'disabled')

    def refresh(self, current=None, values=''):
        self.controls()
        session = self.panel.session
        self.lines.delete(0, 'end')
        self.sites = []
        self.locals.set('Locals · pause to inspect')
        if not session:
            return
        if session.paused:
            self.show()
            self.panel.prompt.set('Paused · Step into, Step over or Continue')
            if values.startswith('No live'):
                values = 'No live integers. Step past entry.'
            self.locals.set('Locals\n' + values.strip())
        elif session.pause_next:
            self.panel.prompt.set('Debug next · enter a submission')
        for cell, source in enumerate(session.journal.cells, 1):
            for row, line in enumerate(source.splitlines(), 1):
                site = (cell, row)
                mark = '●' if site == session.break_at else ' '
                self.sites.append(site)
                self.lines.insert('end', f'{mark} {cell}:{row}  {line}')
                if site == current:
                    self.lines.selection_set('end')
                    self.lines.see('end')

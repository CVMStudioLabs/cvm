"""Interactive source and locals views. All VM queries run on the prompt worker."""
import tkinter as tk
from tkinter import ttk


class Inspector:
    def __init__(self, panel, toolbar):
        self.panel = panel
        self.buttons = {}
        for label, command in [('Debug next', ':debug'), ('Step into', ':step'),
                               ('Step over', ':next'), ('Out', ':out'), ('Continue', ':continue')]:
            button = ttk.Button(toolbar, text=label, width=-1, command=lambda c=command: self.send(c))
            button.pack(side='left', padx=1)
            self.buttons[command] = button
        self.toggle = ttk.Button(toolbar, text='Source', width=-1, command=self.visibility)
        self.toggle.pack(side='left', padx=2)
        self.local_button = ttk.Button(toolbar, text='Locals', width=-1, command=self.toggle_locals)
        self.local_button.pack(side='left')
        self.variable_button = ttk.Button(toolbar, text='Variables', width=-1, command=self.toggle_variables)
        self.frame = ttk.Frame(panel)
        self.variable_frame = ttk.Frame(self.frame)
        self.variables = ttk.Treeview(self.variable_frame, columns=('Name', 'Type', 'Value'),
                                      show='headings', height=4, selectmode='browse')
        for title, width in [('Name', 92), ('Type', 76), ('Value', 100)]:
            self.variables.heading(title, text=title)
            self.variables.column(title, width=width, minwidth=48)
        scroll_values = ttk.Scrollbar(self.variable_frame, command=self.variables.yview)
        self.variables.configure(yscrollcommand=scroll_values.set)
        scroll_values.pack(side='right', fill='y')
        self.variables.pack(fill='both', expand=True)
        self.heading = ttk.Label(self.frame, text='Click a line to toggle a breakpoint')
        self.locals = tk.StringVar()
        self.local_view = ttk.Label(self.frame, textvariable=self.locals, justify='left', wraplength=240)
        theme = panel.app.theme
        self.lines = tk.Listbox(self.frame, width=32, height=4, font=panel.app.mono,
                                exportselection=False, bg=theme['panel'], fg=theme['text'],
                                selectbackground=theme['selection'], selectforeground=theme['text'])
        self.scroll = scroll = ttk.Scrollbar(self.frame, command=self.lines.yview)
        self.lines.configure(yscrollcommand=scroll.set)
        scroll.pack(side='right', fill='y')
        self.lines.pack(fill='both', expand=True)
        self.lines.bind('<ButtonRelease-1>', self.clicked)
        self.lines.bind('<Return>', self.clicked)
        self.lines.bind('<Shift-ButtonRelease-1>', self.run_to)
        self.lines.bind('<Shift-Return>', self.run_to)
        self.refresh()
        # The output scrollbar is created after the inspector.
        self.panel.after_idle(self.initial_layout)

    def initial_layout(self):
        history = self.panel.app.history
        self.show(history.get('prompt_source') is True, history.get('prompt_locals') is True)

    def fit(self, width):
        narrow = width < self.frame.winfo_reqwidth() + 310
        if narrow and self.frame.winfo_manager():
            self.frame.pack_forget()
            self.collapsed = True
        elif not narrow and getattr(self, "collapsed", False):
            self.initial_layout()

    def visibility(self):
        self.show(not bool(self.lines.winfo_manager()), bool(self.local_view.winfo_manager()))

    def toggle_variables(self):
        history = self.panel.app.history
        history['prompt_variables'] = not history.get('prompt_variables')
        self.initial_layout()
        if history['prompt_variables'] and self.panel.session:
            self.panel.start_request(None, None)

    def toggle_locals(self):
        self.show(bool(self.lines.winfo_manager()), not bool(self.local_view.winfo_manager()))

    def show(self, source=True, locals_visible=True):
        self.collapsed = False
        history = self.panel.app.history
        history['prompt_source'] = source
        history['prompt_locals'] = locals_visible
        for child in self.frame.pack_slaves():
            child.pack_forget()
        variables = history.get('prompt_variables') is True
        if not source and not locals_visible and not variables:
            self.frame.pack_forget()
            return
        if not self.frame.winfo_manager():
            self.frame.pack(side='right', fill='y', before=self.panel.output_scroll)
        if variables:
            self.variable_frame.pack(side='bottom', fill='both', expand=not source)
        if locals_visible:
            self.local_view.pack(side='bottom', anchor='w')
        if source:
            self.heading.pack(anchor='w')
            self.scroll.pack(side='right', fill='y')
            self.lines.pack(fill='both', expand=True)
        self.panel.output.after_idle(self.panel.output.see, 'end')

    def send(self, command):
        panel = self.panel
        if panel.busy:
            return
        if command == ':debug' and not panel.session and panel.target.get() == 'Pico 2 (Hardware)':
            panel.arm_offline(not panel.offline_debug)
            return
        if command == ":debug" and panel.session and panel.session.pause_next:
            command = ":debug cancel"
        port = None
        if not panel.session and panel.target.get() == 'Pico 2 (Hardware)':
            port = panel.hardware_port()
            if not port:
                return
        panel.write('>>> ' + command + '\n')
        panel.start_request(command, port)

    def run_to(self, event):
        if self.panel.session and self.panel.session.paused and self.lines.curselection():
            cell, row = self.sites[self.lines.curselection()[0]]
            self.send(f':until {cell}:{row}')
        return 'break'

    def clicked(self, event):
        if self.panel.busy or not self.lines.curselection():
            return
        index = self.lines.curselection()[0]
        cell, row = site = self.sites[index]
        self.send(f':break {cell}:{row}')

    def controls(self):
        session = self.panel.session
        self.variable_button.configure(state='disabled' if self.panel.busy else 'normal')
        paused = bool(session and session.paused)
        armed = session.pause_next if session else self.panel.offline_debug
        self.buttons[":debug"].configure(text="Cancel debug" if armed else "Debug next")
        for command, button in self.buttons.items():
            enabled = not self.panel.busy and (not paused if command == ':debug' else paused)
            button.configure(state='normal' if enabled else 'disabled')

    def refresh(self, current=None, values='', rows=()):
        self.variables.delete(*self.variables.get_children())
        for row in rows:
            self.variables.insert('', 'end', values=row)
        self.controls()
        session = self.panel.session
        self.lines.delete(0, 'end')
        self.sites = []
        self.locals.set('Locals · pause to inspect')
        if not session:
            return
        if session.paused:
            if not self.lines.winfo_manager() and not self.local_view.winfo_manager() and not getattr(self, "collapsed", False):
                self.show()
                self.fit(self.panel.winfo_width())
            self.panel.prompt.set('Paused · inspect a local or expression, step or Continue')
            if values.startswith('No live'):
                values = 'No live integers. Step past entry.'
            self.locals.set(values.strip())
        elif session.pause_next:
            self.panel.prompt.set('Continue block · :cancel for input · :debug cancel to disarm'
                                  if session.journal.draft else 'Debug next · enter a submission')
        for cell, source in enumerate(session.journal.cells, 1):
            for row, line in enumerate(source.splitlines(), 1):
                site = (cell, row)
                mark = '●' if site in session.breakpoints else ' '
                self.sites.append(site)
                self.lines.insert('end', f'{mark} {cell}:{row}  {line}')
                if site == current:
                    self.lines.selection_set('end')
                    self.lines.see('end')

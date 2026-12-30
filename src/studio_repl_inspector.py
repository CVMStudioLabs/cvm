"""Interactive source and locals views. All VM queries run on the prompt worker."""
import tkinter as tk
from tkinter import ttk

import studio_help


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
        self.function_button = ttk.Button(toolbar, text='Functions', width=-1, command=self.toggle_functions)
        self.frame = ttk.Frame(panel)
        self.variable_frame = ttk.Frame(self.frame, width=315, height=140)
        # Growing a column must scroll the table, not squeeze the transcript.
        self.variable_frame.pack_propagate(False)
        self.variables = ttk.Treeview(self.variable_frame, columns=('Name', 'Type', 'Value'),
                                      show='headings', height=4, selectmode='browse')
        for title, width in [('Name', 108), ('Type', 87), ('Value', 100)]:
            self.variables.heading(title, text=title)
            self.variables.column(title, width=width, minwidth=48, stretch=False)
        scroll_values = ttk.Scrollbar(self.variable_frame, command=self.variables.yview)
        self.variables.configure(yscrollcommand=scroll_values.set)
        scroll_values.pack(side='right', fill='y')
        across = ttk.Scrollbar(self.variable_frame, orient='horizontal', command=self.variables.xview)
        self.variables.configure(xscrollcommand=across.set)
        across.pack(side='bottom', fill='x')
        self.firmware = ttk.Button(self.variable_frame, command=lambda: studio_help.manual(
            panel.app, 'repl', 'physical-pico-2'))
        self.variables.pack(fill='both', expand=True)
        self.variable_menu = tk.Menu(self.variables, tearoff=False)
        for field in ('Name', 'Type', 'Value'):
            self.variable_menu.add_command(label='Copy ' + field.lower(),
                                           command=lambda col=field: self.copy_field(col))
        self.tip = self.timer = None
        self.variables.bind('<Button-3>', self.popup)
        if self.variables.tk.call('tk', 'windowingsystem') == 'aqua':
            self.variables.bind('<Button-2>', self.popup)
            self.variables.bind('<Control-Button-1>', self.popup)
        self.variables.bind('<Motion>', self.hover)
        for event in ('<Leave>', '<ButtonPress-1>', '<Unmap>', '<MouseWheel>', '<Key>'):
            self.variables.bind(event, self.hide_tip)
        self.panes = tk.PanedWindow(self.frame, orient='vertical', sashwidth=6,
                                    relief='flat', borderwidth=0, opaqueresize=True)
        self.panes.pack(fill='both', expand=True)
        self.panes.bind('<ButtonRelease-1>', self.remember_sizes, add='+')
        self.panes.bind('<Map>', lambda event: panel.after_idle(self.restore_sizes))
        self.function_frame = ttk.Frame(self.panes)
        self.functions = tk.Text(self.function_frame, width=28, height=4, font=panel.app.mono,
                                 wrap='char', state='disabled')
        scroll_functions = ttk.Scrollbar(self.function_frame, command=self.functions.yview)
        scroll_functions.pack(side='right', fill='y')
        self.functions.configure(yscrollcommand=scroll_functions.set)
        self.functions.pack(fill='both', expand=True)
        self.source = ttk.Frame(self.panes)
        self.local_frame = ttk.Frame(self.panes)
        self.heading = ttk.Label(self.source, text='Click a line to toggle a breakpoint')
        self.locals = tk.StringVar()
        self.local_view = tk.Text(self.local_frame, width=26, height=4, state='disabled',
                                  font=panel.app.mono, wrap='char')
        local_scroll = ttk.Scrollbar(self.local_frame, command=self.local_view.yview)
        local_scroll.pack(side='right', fill='y')
        self.local_view.configure(yscrollcommand=local_scroll.set)
        self.locals.trace_add('write', self.update_locals)
        theme = panel.app.theme
        self.lines = tk.Listbox(self.source, width=32, height=4, font=panel.app.mono,
                                exportselection=False, bg=theme['panel'], fg=theme['text'],
                                selectbackground=theme['selection'], selectforeground=theme['text'])
        self.scroll = scroll = ttk.Scrollbar(self.source, command=self.lines.yview)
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

    def copy_field(self, field):
        selected = self.variables.selection()
        if selected:
            self.variables.clipboard_clear()
            self.variables.clipboard_append(self.variables.set(selected[0], field))

    def popup(self, event):
        self.hide_tip()
        item = self.variables.identify_row(event.y)
        if item:
            self.variables.selection_set(item)
            try:
                self.variable_menu.tk_popup(event.x_root, event.y_root)
            finally:
                self.variable_menu.grab_release()
        return 'break'

    def hide_tip(self, event=None):
        if self.timer:
            self.variables.after_cancel(self.timer)
            self.timer = None
        if self.tip:
            self.tip.destroy()
            self.tip = None

    def hover(self, event):
        self.hide_tip()
        table = self.variables
        item = table.identify_row(event.y)
        column = table.identify_column(event.x)
        if item and column in ('#1', '#2', '#3'):
            text = table.set(item, column)
            self.timer = table.after(450, self.show_tip, text, event.x_root, event.y_root)

    def show_tip(self, text, x, y):
        self.timer = None
        self.tip = tip = tk.Toplevel(self.variables)
        tip.wm_overrideredirect(True)
        ttk.Label(tip, text=text, padding=5, wraplength=420, relief='solid').pack()
        tip.update_idletasks()
        left = max(0, min(x + 10, tip.winfo_screenwidth() - tip.winfo_reqwidth()))
        top = y + 18 if y + 18 + tip.winfo_reqheight() < tip.winfo_screenheight() else y - tip.winfo_reqheight()
        tip.geometry(f'+{left}+{max(0, top)}')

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

    def fit_docked(self):
        """Leave room for the selected panes beside the docked transcript."""
        if self.layout and self.panel.expanded is None and self.panel.winfo_viewable():
            minimum = sum(dict(s=90, l=60, v=110, f=55)[key] for key in self.layout)
            self.panel.fit_prompt(225 + minimum + 6 * (len(self.layout) - 1))

    def visibility(self):
        self.show(not bool(self.lines.winfo_manager()), bool(self.local_view.winfo_manager()))
        self.fit_docked()

    def toggle_variables(self):
        history = self.panel.app.history
        history['prompt_variables'] = not history.get('prompt_variables')
        self.initial_layout()
        self.fit_docked()
        if history['prompt_variables'] and self.panel.session:
            self.panel.start_request(None, None)

    def toggle_functions(self):
        history = self.panel.app.history
        history['prompt_functions'] = not history.get('prompt_functions')
        self.initial_layout()
        self.fit_docked()

    def toggle_locals(self):
        self.show(bool(self.lines.winfo_manager()), not bool(self.local_view.winfo_manager()))
        self.fit_docked()

    def show(self, source=True, locals_visible=True):
        self.collapsed = False
        history = self.panel.app.history
        history['prompt_source'] = source
        history['prompt_locals'] = locals_visible
        for child in self.panes.panes():
            self.panes.forget(child)
        self.lines.pack_forget()
        self.local_view.pack_forget()
        variables = history.get('prompt_variables') is True
        functions = history.get('prompt_functions') is True
        self.layout = ''.join(key for key, visible in
                              [('s', source), ('l', locals_visible), ('v', variables), ('f', functions)] if visible)
        if not self.layout:
            self.frame.pack_forget()
            return
        if not self.frame.winfo_manager():
            self.frame.pack(side='right', fill='y', before=self.panel.output_scroll)
        if source:
            self.heading.pack(anchor='w', before=self.scroll)
            self.lines.pack(fill='both', expand=True)
            self.panes.add(self.source, minsize=90, stretch='always')
        if locals_visible:
            self.local_view.pack(fill='both', expand=True)
            self.panes.add(self.local_frame, minsize=44, stretch='always')
        if variables:
            self.panes.add(self.variable_frame, minsize=54, stretch='always')
            # The table is a sibling of the pane manager. Keep it above the sash background.
            self.variable_frame.lift()
        if functions:
            self.panes.add(self.function_frame, minsize=40, stretch='always')
        self.panel.after_idle(self.restore_sizes)
        self.panel.output.after_idle(self.panel.output.see, 'end')

    def update_locals(self, *_):
        self.local_view.configure(state='normal')
        self.local_view.delete('1.0', 'end')
        self.local_view.insert('1.0', self.locals.get())
        self.local_view.configure(state='disabled')

    def remember_sizes(self, event=None):
        """Keep proportional divider positions for each combination of panes."""
        height = self.panes.winfo_height()
        if height > 1 and len(self.layout) > 1:
            self.panel.app.history['prompt_split_' + self.layout] = [
                self.panes.sash_coord(i)[1] / height for i in range(len(self.layout) - 1)]

    def restore_sizes(self):
        sizes = self.panel.app.history.get('prompt_split_' + self.layout)
        height = self.panes.winfo_height()
        if (height > 1 and isinstance(sizes, list) and len(sizes) == len(self.layout) - 1
                and all(type(y) in (int, float) and 0 < y < 1 for y in sizes)):
            for i, y in enumerate(sizes):
                self.panes.sash_place(i, 0, int(y * height))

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

    def explain_values(self, session):
        """Use negotiated capabilities, never an unavailable value or version string."""
        missing = ''
        if session and session.port:
            if session.paused and not session.global_words:
                missing = 'GWORD1'
            elif not session.paused and not session.retained_words:
                missing = 'GVALUE1'
        if missing:
            self.firmware.configure(text=f'No {missing} · Firmware help…')
            self.firmware.pack(fill='x', before=self.variables)
        else:
            self.firmware.pack_forget()
        if self.variable_frame.winfo_manager():
            minimum = 54 + (self.firmware.winfo_reqheight() if missing else 0)
            if int(self.panes.panecget(self.variable_frame, 'minsize')) != minimum:
                self.panes.paneconfigure(self.variable_frame, minsize=minimum)

    def refresh(self, current=None, values='', rows=()):
        self.hide_tip()
        selected = self.variables.selection()
        name = self.variables.set(selected[0], 'Name') if selected else None
        self.variables.delete(*self.variables.get_children())
        for row in rows:
            if row[2] != '—':
                item = self.variables.insert('', 'end', values=row)
                if name == row[0]:
                    self.variables.selection_set(item)
        self.controls()
        session = self.panel.session
        self.explain_values(session)
        signatures = list(session.function_signatures()) if session else []
        self.functions.configure(state='normal')
        self.functions.delete('1.0', 'end')
        self.functions.insert('1.0', 'Functions\n' + ('\n'.join(signatures) or 'No functions yet.'))
        self.functions.configure(state='disabled')
        self.lines.delete(0, 'end')
        self.sites = []
        self.locals.set('Locals · pause to inspect')
        if not session:
            return
        if session.paused:
            if not self.lines.winfo_manager() and not self.local_view.winfo_manager() and not getattr(self, "collapsed", False):
                self.show()
                self.fit_docked()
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

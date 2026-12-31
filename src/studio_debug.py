"""Views of the current cvmdbg snapshot. All evaluation stays in cvmdbg."""
import re
import tkinter as tk
from tkinter import messagebox, simpledialog, ttk


class BreakpointPanel(ttk.Frame):
    """Keep the source identity separate from text shown in the table."""

    def __init__(self, parent, app):
        super().__init__(parent)
        self.app = app
        self.rows = {}
        bar = ttk.Frame(self)
        bar.pack(fill='x')
        self.actions = {}
        for title, command, hint in (
                ('Enable', self.toggle, 'Enable or disable the selected live stop (Space)'),
                ('Remove', self.remove, 'Remove the selected stop (Delete)'),
                ('Remove all', lambda: app.breakpoints(True), 'Clear all stops, including closed files'),
                ('Go to source', self.visit, 'Open the selected source line (Enter)')):
            button = ttk.Button(bar, text=title, command=command, width=-1, state='disabled')
            button.pack(side='left', padx=1)
            button.bind('<Enter>', lambda e, text=hint: self.detail.configure(text=text))
            button.bind('<Leave>', self.describe)
            self.actions[title] = button
        self.undo = ttk.Button(bar, text='Undo clear', width=-1, command=app.undo_clear)
        self.detail = ttk.Label(self, anchor='w', justify='left', wraplength=360)
        # Bound wrapping independently of the table, even for deep paths.
        footer = ttk.Frame(self)
        footer.pack(side='bottom', fill='x', padx=5)
        self.detail.configure(text='A\nB')
        footer.configure(height=self.detail.winfo_reqheight())
        self.detail.configure(text='')
        self.detail.place(in_=footer, relwidth=1, relheight=1)
        self.detail.lift(footer)
        self.detail.bind('<Button-1>', self.show_details)

        self.bind('<Configure>', lambda e: self.detail.configure(wraplength=max(80, e.width-12)))
        self.tree = tree = ttk.Treeview(self, columns=('id', 'state', 'location', 'hits'),
                                      show='headings', height=4, selectmode='browse')
        for field, title, width in [('id', 'ID', 46), ('state', 'State', 90),
                                    ('location', 'Location', 155), ('hits', 'Hits', 54)]:
            tree.heading(field, text=title)
            tree.column(field, width=width, minwidth=36, stretch=field == 'location')
        bar = ttk.Scrollbar(self, command=tree.yview)
        bar.pack(side='right', fill='y')
        tree.configure(yscrollcommand=bar.set)
        tree.pack(fill='both', expand=True)
        tree.bind('<<TreeviewSelect>>', self.describe)
        tree.bind('<F2>', self.show_details)
        tree.bind('<space>', self.toggle)
        tree.bind('<Delete>', self.remove)
        tree.bind('<Return>', self.visit)
        tree.bind('<Double-1>', self.visit)
        self.menu = tk.Menu(tree, tearoff=False)
        self.menu.add_command(label='Remove breakpoint', command=self.remove)
        tree.bind('<Button-3>', self.popup)
        if tree.tk.call('tk', 'windowingsystem') == 'aqua':
            tree.bind('<Control-Button-1>', self.popup)

    def popup(self, event):
        item = self.tree.identify_row(event.y)
        if item:
            self.tree.selection_set(item)
            self.menu.tk_popup(event.x_root, event.y_root)
        return 'break'

    def add(self, path, row, location, state, identifier='', hits='', explanation=''):
        item = self.tree.insert('', 'end', values=(identifier, state, location, hits))
        self.rows[item] = (path, row, identifier, state, explanation)
        if len(self.rows) == 1:
            self.refresh_actions()

    def remember_view(self):
        """Tree item IDs expire when the debugger replaces its snapshot."""
        record = self.selected()
        self.saved_view = (record[:3] if record else None, self.tree.yview()[0])

    def restore_view(self):
        key, offset = getattr(self, 'saved_view', (None, 0))
        for item, record in self.rows.items():
            if record[:3] == key:
                self.tree.selection_set(item)
                self.tree.focus(item)
                break
        self.tree.yview_moveto(offset)

    def clear(self):
        self.tree.delete(*self.tree.get_children())
        self.rows.clear()
        self.refresh_actions()
        self.detail.configure(text='')

    def discard(self, path, row):
        for item, record in list(self.rows.items()):
            if record[:2] == (path, row) and not record[2]:
                self.tree.delete(item)
                del self.rows[item]
        self.describe()

    def selected(self):
        selection = self.tree.selection()
        return self.rows.get(selection[0]) if selection else None

    def refresh_actions(self):
        record = self.selected()
        if self.app.can_undo_clear():
            self.undo.pack(side='left', padx=1)
        else:
            self.undo.pack_forget()
        editable = not self.app.job or self.app.ready
        self.actions['Enable'].configure(text='Disable' if record and record[3] == 'enabled' else 'Enable')
        for name, enabled in (
                ('Enable', self.app.ready and record and record[2]),
                ('Remove', editable and record),
                ('Remove all', editable and self.rows),
                ('Go to source', record and record[0] and record[1])):
            self.actions[name].state(['!disabled' if enabled else 'disabled'])

    def describe(self, event=None):
        self.refresh_actions()
        record = self.selected()
        text = ''
        if record:
            path, row, _, state, explanation = record
            location = f'{self.app.diagnostic_name(path)}:{row}' if path else state
            text = (explanation + '  ·  ' if explanation else '') + location
        self.detail.configure(text=text)

    def show_details(self, event=None):
        record = self.selected()
        if record:
            path, row, _, state, explanation = record
            messagebox.showinfo('Breakpoint', f'{path}:{row}' if path else state,
                                detail=explanation or state, parent=self)
        return 'break'

    def visit(self, event=None):
        record = self.selected()
        if record and record[0] and record[1]:
            self.app.locate(record[0], record[1], tag='cursorline')
        return 'break'

    def remove(self, event=None):
        record = self.selected()
        if record:
            self.app.remove_point(*record[:3])
        return 'break'

    def toggle(self, event=None):
        record = self.selected()
        if self.app.ready and record and record[2]:
            command = 'disable' if record[3] == 'enabled' else 'enable'
            self.app.send(command + ' ' + record[2].lstrip('#'))
        return 'break'


class EntryHint(ttk.Frame):
    """Explain the first source pause without taking focus or changing tabs."""

    def __init__(self, app):
        super().__init__(app.workbench, padding=(6, 3))
        self.app = app
        self.shown = False
        self.message = ttk.Label(self, wraplength=390, justify='left')
        self.dismiss = ttk.Button(self, text='Dismiss', command=self.pack_forget)
        self.disable = ttk.Button(self, text="Don't show again", command=self.disable_hint)
        self.disable.pack(side='right')
        self.dismiss.pack(side='right', padx=4)
        self.message.pack(side='left', fill='x', expand=True)
        self.message.bind('<Configure>', lambda e: self.message.configure(wraplength=max(100, e.width-4)))

    def show_once(self):
        if self.shown or self.app.history.get('hide_debug_hint') is True:
            return
        self.shown = True
        keys = self.app.prefs['keys']
        self.message.configure(text=f"Paused at program entry. Continue ({keys['Run']}) runs to "
                               f"the next breakpoint or exit. Step over ({keys['Next']}) executes one statement.")
        self.pack(before=self.app.layout, fill='x')

    def disable_hint(self):
        self.app.history['hide_debug_hint'] = True
        self.pack_forget()

    def restore(self):
        self.app.history['hide_debug_hint'] = False
        self.shown = False


class Inspector:
    def __init__(self, app, menu):
        self.app = app
        self.running = self.expired = False
        self.entry_hint = EntryHint(app)
        self.details = tk.BooleanVar(master=app.root)
        self.break_id = None
        self.stop_site = self.last_stop = None
        self.boxes = {}
        for key, title in [('frame', 'Stack'), ('point', 'Breakpoints'), ('probe', 'Watches')]:
            if key == 'point':
                self.points = BreakpointPanel(app.logs, app)
                app.logs.add(self.points, text=title)
                continue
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
        app.menus['Debug'] = debug
        from studio_workspace import ACTION_LABELS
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
        action(ACTION_LABELS['Next'], app.buttons['Next'].invoke, keys['Next'])
        action(ACTION_LABELS['Step'], app.buttons['Step'].invoke, keys['Step'])
        action('Step out', lambda: app.send('finish'), 'Shift+F11')
        action('Step instruction', lambda: app.send('si'))
        action('Run to cursor', lambda: self.location('until'), 'Ctrl+F10')
        action('Return to current instruction', lambda: app.send('frame 0'))
        debug.add_separator()
        action('Toggle breakpoint', app.breakpoints, '' if 'F9' in keys.values() else 'F9')
        action('Conditional breakpoint…', lambda: self.location('break'))
        action('Clear all breakpoints', lambda: app.breakpoints(True))
        action('Undo clear breakpoints', app.undo_clear)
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
        action('Inspect framebuffer…', lambda: app.canvas_view.open())
        action('Memory…', lambda: self.ask('mem', 'Offset and byte count', '0 32'))
        for name, command in [('Registers', 'regs'), ('Disassemble', 'disasm'), ('Globals', 'globals')]:
            action(name, lambda cmd=command: app.send(cmd))

        debug.add_separator()
        debug.add_checkbutton(label='Show VM details', variable=self.details,
                              command=self.show_details)
        self.show_details()

    def show_details(self):
        """Keep the original transcript available without changing the active tab."""
        pane = self.app.views['Debugger']
        pane.tag_configure('vm', elide=not self.details.get())
        pane.see('end')

    def transcript(self, line):
        """Collapse the debugger's routine instruction echo, never errors or traps."""
        hit = re.fullmatch(r'breakpoint at pc [0-9]+ [(]#([0-9]+) hit [0-9]+[)]', line.strip())
        if hit:
            self.break_id = hit[1]
        banner = re.fullmatch(r'[0-9]+ instructions, type help for commands', line.strip())
        detail = banner or hit or line.startswith(('-> pc ', 'halted result ', 'breakpoint set pc ')) or re.match(
            r'^[^ ]+ at .+:[0-9]+$', line)
        self.app.log('Debugger', line, detail=bool(detail))

    def describe(self, state):
        """Use the structured stop record and the editor's actual source buffer."""
        app = self.app
        # Inspection and breakpoint commands refresh the snapshot at the
        # same stop. Desktop.send invalidates last_stop before execution.
        if state == 'paused' and self.last_stop and not self.break_id:
            app.status.set(self.last_stop)
            return
        title = state.capitalize()
        if state == 'paused' and self.break_id:
            title += ' at breakpoint ' + self.break_id
            for identity, total in app.hit_totals.items():
                if identity[0] == '#' + self.break_id:
                    title += ' · Hits ' + str(total - app.hit_offsets.get(identity, 0))
                    break
        self.break_id = None
        location = 'PC ' + str(app.pc)
        snippet = ''
        if self.stop_site:
            path, row = self.stop_site
            if row and path.name:
                location = f'{path.name}, line {row}'
                for editor in app.editors:
                    if editor.buf.path == path:
                        snippet = editor.text.get(f'{row}.0', f'{row}.end').strip()[:160]
                        break
        summary = title + ' · ' + location
        app.status.set(summary)
        # Breakpoint installation and inspection also send a ready record.
        if state == 'paused' and self.last_stop != summary:
            self.last_stop = summary
            app.log('Debugger', summary + ('\n    ' + snippet if snippet else '') + '\n')
        elif state == 'halted' and app.exit_status is not None:
            app.log('Debugger', f'Program finished · exit code {app.exit_status}\n')

    def usb_debug(self):
        """Explicit one-time route even when the simulator is selected."""
        self.app.start('debug', usb=True)

    def clear(self):
        self.points.clear()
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
        if self.app.ready and self.app.editors:
            editor = self.app.editors[self.app.session.active]
            line = editor.text.index('insert').split('.')[0]
            sites = self.app.job.sites.get((editor.buf.path, int(line)), {})
            if len(sites) != 1:
                editor.explain_site(int(line), sites)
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

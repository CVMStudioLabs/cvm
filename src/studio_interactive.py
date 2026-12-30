"""An independent, lazily started REPL for the Studio output notebook."""
from pathlib import Path
from dataclasses import dataclass
import queue
import re
import threading
import tkinter as tk
from tkinter import simpledialog, ttk, messagebox, filedialog

import studio_help
import studio_repl_files as files
from studio_repl_review import Review, ProgramPreview
from studio_repl_inspector import Inspector

from studio_repl import COMMANDS, HELP, Session, SessionError, paste_cells


@dataclass
class PreparedLoad:
    path: Path
    debug: bool
    items: list


class LoadConflict(simpledialog.Dialog):
    def __init__(self, panel, names):
        self.names = names
        super().__init__(panel, 'Declarations already in this session')

    def body(self, parent):
        summary = ', '.join(self.names[:10]) + (' …' if len(self.names) > 10 else '')
        ttk.Label(parent, text=f'Already declared: {summary}\n'
                  'A fresh session clears existing variables and breakpoints. Loading into '
                  'this session can run earlier lines before a duplicate stops the file.',
                  wraplength=440).pack()

    def buttonbox(self):
        bar = ttk.Frame(self)
        bar.pack(fill='x')
        for label, result in [('Start fresh and load', 'fresh'), ('Load into current session', 'current')]:
            ttk.Button(bar, text=label, command=lambda r=result: self.choose(r)).pack(side='left')
        ttk.Button(bar, text='Cancel', command=self.cancel).pack(side='right')
        self.bind('<Escape>', self.cancel)

    def choose(self, result):
        self.result = result
        self.cancel()


class RetryEditor(simpledialog.Dialog):
    """Edit one file submission. The normal USB review still follows."""

    def __init__(self, panel):
        self.session = panel.session
        super().__init__(panel, 'Edit and retry · ' + panel.language.get() + ' · ' + panel.target.get())

    def body(self, parent):
        from tkinter.scrolledtext import ScrolledText
        _, source, line = self.session.file_fault
        source, error = self.session.file_edit or (source, self.session.file_error)
        ttk.Label(parent, text=f'{self.session.loaded_path} · line {line}', wraplength=510).pack(anchor='w')
        if self.session.file_edit:
            ttk.Label(parent, text='Latest failed edit · Restore original returns to the loaded file text.').pack(anchor='w')
        self.diagnostic = ScrolledText(parent, height=4, width=60, wrap='word')
        self.diagnostic.insert('1.0', error)
        self.diagnostic.configure(state='disabled')
        self.diagnostic.pack(fill='x')
        self.editor = ScrolledText(parent, height=8, width=60, wrap='none', undo=True)
        self.editor.insert('1.0', source)
        self.editor.pack(fill='both', expand=True)
        self.editor.mark_set('insert', '1.0')
        return self.editor

    def buttonbox(self):
        bar = ttk.Frame(self)
        bar.pack(fill='x')
        ttk.Button(bar, text='Retry', command=self.ok).pack(side='left')
        ttk.Button(bar, text='Restore original', command=self.restore).pack(side='left')
        ttk.Button(bar, text='Cancel', command=self.cancel).pack(side='right')
        self.bind('<Escape>', self.cancel)

    def restore(self):
        """Restore the file text without committing a retry."""
        self.editor.delete('1.0', 'end')
        self.editor.insert('1.0', self.session.file_original)
        self.editor.focus_set()

    def validate(self):
        try:
            cells = paste_cells(self.session.journal.language.upper(), self.editor.get('1.0', 'end-1c'))
            if len(cells) != 1:
                raise SessionError('Enter one complete submission.')
            self.session.check_replacement(cells[0])
        except SessionError as error:
            messagebox.showerror('Edit and retry', str(error), parent=self)
            return False
        self.result = cells[0]
        return True


class FileReview(simpledialog.Dialog):
    """Show the in-memory source that will actually run, even if the file changed."""

    def __init__(self, panel, action=''):
        self.session = panel.session
        self.action = action
        super().__init__(panel, 'Review file · ' + panel.language.get() + ' · ' + panel.target.get())

    def body(self, parent):
        session = self.session
        ttk.Label(parent, text=str(session.loaded_path), wraplength=500).pack(anchor='w')
        if self.action:
            warning = ('Retry only the failed submission' if self.action.startswith(':retry')
                       else 'Run pending submissions')
            detail = (f'{warning} on {session.port}. Device outputs may change.' if session.port else
                      'Repeat the failed row below. Choose Cancel to edit instead.')
            ttk.Label(parent, text=detail,
                      wraplength=500).pack(anchor='w')
        view = tk.Text(parent, width=62, height=14, wrap='word')
        scroll = ttk.Scrollbar(parent, command=view.yview)
        view.configure(yscrollcommand=scroll.set)
        scroll.pack(side='right', fill='y')
        view.pack(fill='both', expand=True)
        focus = None
        for state, line, source in session.file_rows():
            if focus is None and state in ('Paused', 'Failed', 'Rejected', 'Pending'):
                focus = view.index('end-1c')
            view.insert('end', f'{state} · line {line}\n{source}\n\n')
        if session.file_fault and self.action in ('', ':retry'):
            if self.action:
                focus = view.index('end-1c')
            view.insert('end', session.retry_preview())
        elif self.action.startswith(':retry '):
            focus = view.index('end-1c')
            view.insert('end', 'Replacement to run\n' + self.action.partition(' ')[2].strip())
        view.configure(state='disabled')
        if focus:
            view.yview(focus)
        return view

    def buttonbox(self):
        box = ttk.Frame(self)
        box.pack(fill='x')
        cancel = ttk.Button(box, text='Cancel' if self.action else 'Close', command=self.cancel)
        cancel.pack(side='right')
        if self.action:
            label = 'Retry on hardware' if self.action.startswith(':retry') else 'Resume on hardware'
            if not self.session.port:
                label = 'Repeat failed row'
            ttk.Button(box, text=label, command=self.ok).pack(side='left')
        self.bind('<Escape>', self.cancel)

    def apply(self):
        self.result = True


class PastePreview(Review):
    """Edit individual submissions, preserving validated boundaries."""
    INSERT = object()

    def __init__(self, panel, cells, retry=False, offer_insert=False):
        self.offer_insert = offer_insert
        self.language = panel.language.get()
        self.retry = retry
        self.target = panel.target.get()
        super().__init__(panel, [(text, '') for text in cells],
                         f'Paste and Run · {self.language} · {self.target}')

    def buttonbox(self):
        box = ttk.Frame(self)
        box.pack(fill='x')
        if self.retry:
            ttk.Button(box, text='Skip first', command=self.skip_first).pack(side='left')
        action = 'Run separately' if self.offer_insert else 'Run'
        ttk.Button(box, text='Retry' if self.retry else action, command=self.ok).pack(side='left')
        if self.offer_insert:
            ttk.Button(box, text='Insert original as one block', command=self.insert_block).pack(side='left')
        ttk.Button(box, text='Cancel', command=self.cancel).pack(side='right')
        self.bind('<Escape>', self.cancel)

    def insert_block(self):
        self.result = self.INSERT
        self.cancel()

    def skip_first(self):
        self.store()
        if self.rows:
            self.rows.pop(0)
            self.refresh(0)
        self.ok()

    def validate(self):
        if not super().validate():
            return False
        cells = [text for text, reason in self.rows if not reason]
        try:
            if cells and paste_cells(self.language, '\n'.join(cells)) != [s.strip() for s in cells]:
                raise SessionError('Keep one complete submission per row.')
        except SessionError as exc:
            messagebox.showerror('Review paste', str(exc), parent=self)
            return False
        if cells and 'Hardware' in self.target:
            return messagebox.askyesno('Run on hardware?',
                f'Run {len(cells)} submissions? Device writes may repeat.', default='no', parent=self)
        return True

    def apply(self):
        self.result = [text for text, reason in self.rows if not reason]


class Interactive(ttk.Frame):
    """All monitor traffic runs off the Tk thread, one submission at a time."""

    def __init__(self, app):
        super().__init__(app.logs)
        self.app = app
        self.session = None
        self.busy = self.closed = False
        self.opened = self.standalone = False
        self.expanded = None
        self.saved = None
        self.offline_debug = False
        self.usb_status = 'Disconnected'
        self.session_paths = {}
        self.batch = []
        self.batch_fault = None
        self.history = []
        self.index = 0
        self.scratch = ''
        self.responses = queue.Queue()
        self.language = tk.StringVar(value='BASIC')
        self.target = tk.StringVar(value='Desktop VM')
        self.selection = (self.language.get(), self.target.get())
        bar = ttk.Frame(self)
        bar.pack(fill='x')
        self.selectors = []
        for var, values in [(self.language, ('BASIC', 'C')),
                            (self.target, ('Desktop VM', 'Pico 2 (Simulator)', 'Pico 2 (Hardware)'))]:
            ttk.Label(bar, text='Language' if not self.selectors else 'Target').pack(side='left', padx=4)
            box = ttk.Combobox(bar, textvariable=var, values=values, state='readonly',
                               width=max(map(len, values)))
            box.pack(side='left')
            box.bind('<<ComboboxSelected>>', self.change_selection)
            self.selectors.append(box)
        self.file_button = ttk.Menubutton(bar, text='Session', width=-1)
        menu = tk.Menu(self.file_button, tearoff=False)
        self.file_button.configure(menu=menu)
        self.file_button.pack(side='left')
        menu.add_command(label='Open Session…', command=self.open_session)
        menu.add_command(label='Review and replay…', command=self.review)
        menu.add_command(label='Save Session…', command=self.save_session)
        menu.add_command(label='Reopen last session for this target', command=self.reopen_last)
        menu.add_command(label='Paste and Run…', command=self.paste_run)
        menu.add_command(label='Recover paste…', command=lambda: self.paste_run(True))
        menu.add_separator()
        for label, action in [('Open as source file', 'file'), ('Create project from session…', 'project'),
                              ('Copy as runnable program', 'copy')]:
            menu.add_command(label=label, command=lambda a=action: self.program(a, preview=True))
        menu.add_command(label='Export Program…', command=lambda: self.save_copy(False, preview=True))
        menu.add_command(label='Save Transcript…', command=lambda: self.save_copy(True))
        self.example_button = ttk.Menubutton(bar, text='Examples', width=-1)
        self.example_choices = tk.Menu(self.example_button, tearoff=False, postcommand=self.example_menu)
        self.example_button.configure(menu=self.example_choices)
        self.example_button.pack(side='left')
        self.help_button = ttk.Button(bar, text='Help', width=-1,
                                      command=lambda: studio_help.manual(app, 'repl', 'first-session'))
        self.help_button.pack(side='left')
        self.reset_button = ttk.Button(bar, text='Reset', command=self.reset, width=-1)
        self.reset_button.pack(side='right')
        self.send = ttk.Button(bar, text='Enter', command=self.submit, width=-1)
        self.send.pack(side='right')
        info = ttk.Frame(self)
        info.pack(fill='x')
        self.expand_button = ttk.Button(info, text='Expand', command=self.expand, width=-1)
        self.expand_button.pack(side='right')
        self.connection = ttk.Button(info, command=self.connect, width=-1)
        self.setup = ttk.Button(bar, text='USB setup', command=self.usb_setup, width=-1)
        self.led = ttk.Label(info)
        self.led.pack(side='left', padx=4)
        self.device = ttk.Label(info)
        self.device.pack(side='left')
        self.show_target()
        self.inspector = Inspector(self, info)
        self.cancel_input = ttk.Button(info, text='Cancel input', width=-1,
                                       command=lambda: self.inspector.send(':cancel'))
        self.app.logs.bind('<<NotebookTabChanged>>', lambda e:
                           self.restore() if self.app.logs.select() != str(self) else None, add='+')
        self.prompt = tk.StringVar(value='Ready')
        ttk.Label(self, textvariable=self.prompt).pack(side='bottom', anchor='w')
        self.input = tk.Text(self, height=2, width=20, font=app.mono, undo=True,
                             bg=app.theme['panel'], fg=app.theme['text'],
                             insertbackground=app.theme['text'])
        self.input.pack(fill='x', side='bottom')
        self.input.tag_configure('keyword', foreground=app.theme['accent'])
        self.input.bind('<KeyRelease>', self.highlight)
        self.input.bind('<Return>', self.submit)
        self.input.bind('<<Paste>>', self.clipboard_paste)
        self.input.bind('<Tab>', self.complete_command)
        self.input.bind('<Control-r>', self.search_history)
        menu.add_command(label='Search history…', command=self.search_history)
        menu.add_command(label='Pico 2 firmware instructions…',
                         command=lambda: studio_help.manual(app, 'repl', 'physical-pico-2'))
        menu.add_separator()
        menu.add_command(label='Load source file…', command=self.load_source)
        menu.add_command(label='Debug source file…', command=lambda: self.load_source(True))
        menu.add_command(label='Resume loaded file', command=lambda: self.file_command(':resume'))
        menu.add_command(label='Discard remaining submissions', command=self.discard_file)
        menu.add_command(label='Edit and retry…', command=self.edit_retry)
        menu.add_command(label='Review pending file…', command=self.review_file)
        self.review_saved = ttk.Button(self, text='Review and replay…', command=self.review)
        self.file_actions = ttk.Frame(self)
        ttk.Button(self.file_actions, text='Review file…', command=self.review_file).pack(side='left')
        self.queue_buttons = {'edit': ttk.Button(self.file_actions, text='Edit and retry…',
                                                 command=self.edit_retry, width=-1)}
        for label, command in [('Repeat failed row…', ':retry'), ('Skip', ':skip'), ('Resume file', ':resume')]:
            button = ttk.Button(self.file_actions, text=label, width=-1,
                                command=lambda c=command: self.file_command(c))
            self.queue_buttons[command] = button
        self.discard_button = ttk.Button(self.file_actions, text='Discard remaining',
                                         command=self.discard_file)
        self.discard_button.pack(side='right')
        self.input.bind('<Shift-Return>', lambda e: None)
        for key, step in [('Up', -1), ('Down', 1)]:
            self.input.bind('<'+key+'>', lambda e, s=step: self.navigate(s))
            self.input.bind('<Alt-'+key+'>', lambda e, s=step: self.recall(s))
        self.output = tk.Text(self, height=4, width=20, font=app.mono, wrap='word',
                              bg=app.theme['console'], fg=app.theme['console_text'], state='disabled')
        self.output.tag_configure('error', background=app.theme['error_line'],
                                  foreground=app.theme['text'])
        self.output_scroll = scroll = ttk.Scrollbar(self, command=self.output.yview)
        scroll.pack(side='right', fill='y')
        self.output.configure(yscrollcommand=scroll.set)
        self.output.pack(fill='both', expand=True)
        self.write('Try 6 * 7 or choose Examples. Enter submits, Shift+Enter adds a line.\n'
                   'Use :help for commands or Help for a walkthrough.\n')
        self.more = ttk.Menubutton(bar, text='More', width=-1)
        self.overflow = tk.Menu(self.more, tearoff=False, postcommand=self.fill_more)
        self.more.configure(menu=self.overflow)
        self.labels = [w for w in bar.winfo_children() if isinstance(w, ttk.Label)]
        self.bind('<Configure>', lambda e: self.fit_toolbar())
        self.bind('<Destroy>', self.dispose)

    def fill_more(self):
        menu = self.overflow
        menu.delete(0, 'end')
        for button in self.hidden:
            options = dict(label=button.cget('text'), state=button.cget('state'))
            if isinstance(button, ttk.Menubutton):
                menu.add_cascade(menu=button.cget('menu'), **options)
            else:
                menu.add_command(command=button.invoke, **options)

    def fit_toolbar(self, width=None):
        """Reserve the selectors and overflow before allocating optional actions."""
        width = width or self.winfo_width()
        if width <= 1:
            return
        usb = 'Hardware' in self.target.get()
        first = [self.send, self.file_button, self.example_button, self.reset_button,
                 self.help_button] + ([self.setup] if usb else [])
        inspector = self.inspector
        self.cancel_input.pack_forget()
        draft = [self.cancel_input] if self.session and self.session.journal.draft else []
        second = draft + ([self.connection] if usb else []) + [self.expand_button, self.led, self.device,
                  *inspector.buttons.values(), inspector.toggle, inspector.local_button, inspector.variable_button, inspector.function_button]
        self.hidden = []
        for widget in [*self.labels, *self.selectors, *first, *second, self.more]:
            widget.pack_forget()
        space = width - sum(w.winfo_reqwidth() for w in self.selectors) - self.more.winfo_reqwidth()
        labels = space > sum(w.winfo_reqwidth() for w in self.labels + first) + 16
        for label, box in zip(self.labels, self.selectors):
            if labels:
                label.pack(side='left', padx=4)
                space -= label.winfo_reqwidth()+8
            box.pack(side='left')
        for row, available in ((first, space), (second, width)):
            for widget in row:
                size = widget.winfo_reqwidth()
                if size <= available:
                    widget.pack(side='left')
                    available -= size
                elif not isinstance(widget, ttk.Label):
                    self.hidden.append(widget)
        if self.hidden:
            self.more.pack(side='right')
        inspector.fit(width)

    def examples(self):
        """Offer one editable submission per action, never a batch of device writes."""
        c = self.language.get() == 'C'
        yield 'Arithmetic', '6 * 7'
        yield 'Variable · define', 'int value = 21;' if c else 'DIM value = 21'
        yield 'Variable · use', 'value * 2' if c else 'PRINT value * 2'
        yield 'Function · define', ('int twice(int n) {\n    return n * 2;\n}' if c else
                                    'FUNCTION twice(n)\n    RETURN n * 2\nEND FUNCTION')
        yield 'Function · call', 'twice(21)'
        yield 'Debug · pause on next input', ':debug'
        if self.target.get() != 'Desktop VM':
            if c:
                yield 'LED · include board header first', '#include <hal/board.h>'
            yield 'LED · toggle', 'gpio_toggle(CVM_LED_GREEN);' if c else 'GPIO_TOGGLE LED_GREEN'
            yield 'LED · read', 'gpio_get(CVM_LED_GREEN)' if c else 'PRINT GPIO_GET(LED_GREEN)'
            yield 'Board information', ':board'

    def example_menu(self):
        menu = self.example_choices
        menu.delete(0, 'end')
        for label, code in self.examples():
            menu.add_command(label=label, command=lambda text=code: self.insert_example(text))

    def insert_example(self, text):
        if self.busy:
            return
        if self.session and (self.session.journal.draft or self.session.paused):
            self.write('Finish the block, use :cancel or continue debugging before inserting code.\n')
            return
        if self.input.get('1.0', 'end-1c') and not messagebox.askyesno(
                'Insert example', 'Replace the unsent input?', parent=self, default='no'):
            return
        self.input.delete('1.0', 'end')
        self.input.insert('1.0', text)
        self.input.configure(height=max(2, len(text.splitlines())))
        self.highlight()
        self.input.focus_set()
        self.prompt.set('Review this example, then press Enter to submit')

    def open(self):
        self.opened = True
        welcome = self.app.welcome.winfo_manager()
        if welcome:
            self.standalone = True
            self.app.welcome.pack_forget()
            self.app.workbench.pack(fill='both', expand=True)
        self.app.show_output(self)
        if welcome:
            for page in self.app.logs.tabs():
                if page != str(self):
                    self.app.logs.hide(page)
        if self.expanded is None and (welcome or self.app.history.get('prompt_expanded') is True):
            self.expand()
        elif self.expanded is None:
            self.fit_prompt()
        self.input.focus_set()

    def fit_prompt(self, minimum=265):
        """Give split mode room for both the editor and the prompt."""
        app = self.app
        app.root.update_idletasks()
        if app.visible(app.lower):
            height = app.center.winfo_height()
            app.center.sashpos(0, max(90, min(app.center.sashpos(0), height - minimum)))
        self.after_idle(self.output.see, 'end')

    def expand(self):
        """Focus the prompt without changing saved editor layout preferences."""
        app = self.app
        if self.expanded is not None:
            standalone = self.standalone
            self.restore()
            if standalone:
                app.workbench.pack_forget()
                app.welcome.pack(fill='both', expand=True)
            else:
                app.history['prompt_expanded'] = False
                self.fit_prompt()
            return
        if not self.standalone:
            app.history['prompt_expanded'] = True
        if app.job or not app.visible(app.lower):
            return
        app.root.update_idletasks()
        hidden = [w for w in (app.side, app.right, app.tools, app.bottom) if app.visible(w)]
        self.expanded = app.center.sashpos(0), hidden
        for widget in hidden:
            app.toggle_panel(widget)
        app.editor_header.pack_forget()
        app.entry.pack_forget()
        app.root.update_idletasks()
        app.center.sashpos(0, 0)
        self.expand_button.configure(text='Welcome' if self.standalone else 'Show editor')
        self.after_idle(self.output.see, 'end')
        self.input.focus_set()

    def restore(self):
        if self.expanded is None:
            return
        app = self.app
        if self.standalone:
            self.standalone = False
            app.output_mode()
        position, hidden = self.expanded
        self.expanded = None
        for widget in hidden:
            if not app.visible(widget):
                app.toggle_panel(widget)
        app.editor_header.pack(fill='x', before=app.workbench.pack_slaves()[0])
        app.entry.pack(side='bottom', fill='x', padx=5, pady=4, before=app.logs)
        app.root.update_idletasks()
        if app.visible(app.lower):
            app.center.sashpos(0, position)
        self.expand_button.configure(text='Expand')

    def usb_setup(self):
        if self.busy or self.session:
            self.write('Disconnect Interactive before testing the USB port.\n')
            return
        import studio_monitor
        studio_monitor.connect(self.app)

    def connect(self):
        if self.busy:
            return
        if self.session:
            if self.confirm_exit("disconnecting"):
                self.end_session()
            return
        port = self.hardware_port()
        if port:
            self.start_request(':board', port)

    def show_target(self, board=''):
        usb = self.target.get() == 'Pico 2 (Hardware)'
        if usb:
            self.connection.pack(side='right')
            self.setup.pack(side='left')
            if self.busy:
                label = 'Busy'
            elif self.session:
                state = 'Disconnected' if self.session.peer.closed else 'Connected'
                label = f'{state} · {self.session.port}'
                self.connection.configure(text='Disconnect')
                if self.session.peer.closed:
                    label += ' · release to retry'
            else:
                label = self.usb_status
                self.connection.configure(text='Connect')
        else:
            self.connection.pack_forget()
            self.setup.pack_forget()
            label = (board or 'GP25 LOW time=0 ms') if 'Simulator' in self.target.get() else 'Local VM'
        self.device.configure(text=label)
        self.led.configure(text='●' if 'GP25 HIGH' in label else '○' if 'GP25 LOW' in label else '',
                           foreground=self.app.theme['accent'] if 'HIGH' in label else self.app.theme['muted'])

        if hasattr(self, 'more'):
            self.fit_toolbar()

    def can_export(self):
        if self.session.file_fault:
            self.write('Resolve the file error before exporting. Use :retry, :skip or :discard.\n', True)
            return False
        if self.session.loaded:
            self.write('Use :resume to finish the loaded file before export.\n', True)
            return False
        if self.batch:
            self.write('Recover the interrupted paste before export.\n', True)
            return False
        if self.session.faults:
            self.write('Faulted or unfinished submission. Use Session → Review and replay before export.\n', True)
            return False
        return not self.session.held or messagebox.askyesno(
            'Incomplete program', 'Exclude inactive submissions from the program?', parent=self, default='no')

    def program(self, action, preview=False):
        """Convert accepted code only. Neither conversion nor copying runs it."""
        from pathlib import Path
        from studio_settings import WORKSPACE_TARGETS, USB_TARGET
        from studio_session import new_project, Session as Project
        if self.busy or self.app.job:
            self.write('Wait for the current command or program to finish.\n', True)
            return
        if not self.session or not self.session.journal.cells:
            self.write('Submit code before creating a program.\n', True)
            return
        if self.session.paused or self.session.journal.draft or self.input.get('1.0', 'end-1c'):
            self.write('Finish debugging and submit or clear pending input first.\n', True)
            return
        suffix = '.bas' if self.language.get() == 'BASIC' else '.c'
        if not self.can_export():
            return
        source = ProgramPreview(self).result if preview else self.session.export()
        if source is None:
            return
        target = self.target.get()
        board, usb = WORKSPACE_TARGETS[target], target == USB_TARGET
        app = self.app
        try:
            if action == 'copy':
                self.clipboard_clear()
                self.clipboard_append(source)
                self.write('Program copied. Running it repeats the accepted submissions.\n')
                return
            if action == 'file':
                if app.session and app.session.project:
                    app.close_project()
                    if app.session.project:
                        return
                app.new_file(suffix, program=source, target=(board, usb))
            else:
                folder = app.choose_project_folder(app.root, 'InteractiveExample')
                if not folder or not app.confirm():
                    return
                path = new_project(Path(folder), board, 'Debug', [('main'+suffix, source.encode('utf-8'))])
                if usb:
                    Project(path).configure('Debug', board, usb=True)
                app.load(path, confirmed=True)
            app.show_output(app.views['Console'])
            if usb:
                app.status.set('Disconnect Interactive before using Run or Debug over USB.')
        except (OSError, ValueError, tk.TclError) as exc:
            messagebox.showerror('Interactive program', str(exc), parent=self)


    def save_copy(self, transcript, preview=False):
        if self.busy:
            return
        if not transcript and (not self.session or not self.session.journal.cells):
            self.write('Enter code before exporting a program.\n', error=True)
            return
        if not transcript and not self.can_export():
            return
        if not transcript:
            source = ProgramPreview(self).result if preview else self.session.export()
            if source is None:
                return
        suffix = '.txt' if transcript else ('.bas' if self.language.get() == 'BASIC' else '.c')
        path = filedialog.asksaveasfilename(parent=self, defaultextension=suffix,
                                            title='Save transcript' if transcript else 'Export program')
        if path:
            try:
                files.save_text(path, self.output.get('1.0', 'end-1c') if transcript else source)
            except (OSError, ValueError) as exc:
                messagebox.showerror('Interactive', str(exc), parent=self)
                return
            self.write(f'Saved {path}\n')

    def reopen_last(self):
        path = self.session_paths.get(self.selection)
        if path:
            self.open_session(path)
        else:
            self.write('No saved session for this language and target. Use Open Session.\n')

    def open_session(self, path=None):
        """Never select hardware from a file or replay unconfirmed source."""
        if self.busy:
            return
        path = path or filedialog.askopenfilename(parent=self, title='Open Interactive session',
                                          filetypes=[('Interactive session', '*.cvmrepl')])
        if not path:
            return
        try:
            data = files.read_session(path)
        except (OSError, ValueError, RecursionError) as exc:
            messagebox.showerror('Open Interactive session', str(exc), parent=self)
            return
        self.replay(path, data)

    def review(self):
        if self.busy or not self.session:
            return
        language, cells, draft, unsent, faults, held = self.snapshot()
        self.replay(None, dict(language=language, cells=cells, draft=draft,
                               input=unsent, faults=faults, held=held))

    def replay(self, path, data):
        target = self.target.get()
        data['edited'] = not path
        if not path or data.get('faults') or data.get('held'):
            rows = files.review_rows(data['cells'], data.get('faults', ()), data.get('held', {}))
            reviewed = Review(self, rows).result
            if reviewed is None:
                return
            # Opening the dialog alone does not change the saved source.
            data['edited'] = not path or reviewed != rows
            data['cells'], data['held'] = files.partition(reviewed)
        port = self.session.port if self.session else None
        if target == 'Pico 2 (Hardware)' and not port:
            port = self.hardware_port()
            if not port:
                return
        hardware = target == 'Pico 2 (Hardware)'
        destination = f'{target} on {port}' if hardware else target
        title = 'Replay on hardware?' if hardware else 'Replay trusted source?'
        warning = 'Physical outputs can change again. ' if hardware else ''
        if not messagebox.askyesno(title,
                f"Run {len(data['cells'])} {data['language']} submissions on {destination}?\n"
                f'{warning}Only open files you trust. This replaces the current session and repeats '
                'side effects, including device writes. Execution stops on the first error.',
                parent=self, default='no'):
            return
        if not self.confirm_exit("opening another session"):
            return
        self.end_session()
        self.language.set(data['language'])
        self.selection = self.language.get(), target
        self.input.delete('1.0', 'end')
        self.input.insert('1.0', data['input'])
        self.input.edit_reset()
        self.highlight()
        self.write(f"Opening {path or 'reviewed session'} on {target}\n")
        if path:
            self.session_paths[self.selection] = path
        self.start_request(data, port)

    def hardware_port(self):
        import studio_monitor
        if self.app.job and self.app.job.port:
            self.write('Stop hardware execution before connecting.\n', error=True)
            return ''
        return studio_monitor.execution_port(self.app, 'run interactive code')

    def snapshot(self):
        journal = self.session.journal if self.session else None
        cells = list(journal.cells) if journal else []
        draft = list(journal.draft) if journal else []
        unsent = self.input.get('1.0', 'end-1c')
        faults, held = [], {}
        correction = None
        if journal and self.session.file_fault and self.session.file_edit:
            text, error = self.session.file_edit
            correction = [text, dict(original=self.session.file_original, diagnostic=error)]
        if journal:
            cells = []
            for i in range(len(journal.cells)+1):
                inactive = self.session.held.get(str(i), [])
                if inactive:
                    held.setdefault(str(len(cells)), []).extend(row[:] for row in inactive)
                if i < len(journal.cells):
                    if correction and self.session.file_fault[0] == i+1:
                        held.setdefault(str(len(cells)), []).append(correction)
                        continue
                    source = self.session.active_source(i+1)
                    if source is None:
                        continue
                    cells.append(source)
                    if i+1 in self.session.faults:
                        faults.append(len(cells))
        # Uploaded faults already have a VM identity. Only save the remaining tail.
        pending = self.batch[1:] if self.batch_fault else self.batch
        if journal and self.session.file_fault and self.session.file_fault[0] is None:
            held.setdefault(str(len(cells)), []).append(correction or [self.session.file_fault[1], 'rejected'])
        if journal and self.session.loaded:
            pending = [cell for cell, _ in self.session.loaded] + pending
        if pending:
            held.setdefault(str(len(cells)), []).extend([[cell, 'unsubmitted'] for cell in pending])
        return self.language.get(), cells, draft, unsent, faults, held

    def save_session(self):
        if self.busy:
            return False
        path = filedialog.asksaveasfilename(parent=self, title='Save Interactive session',
                                            defaultextension='.cvmrepl')
        if not path:
            return False
        snapshot = self.snapshot()
        try:
            files.save_text(path, files.encode(*snapshot))
        except (OSError, ValueError) as exc:
            messagebox.showerror('Save Interactive session', str(exc), parent=self)
            return False
        self.saved = snapshot
        self.session_paths[self.selection] = path
        self.write(f'Saved session to {path}\n')
        return True

    def confirm_exit(self, action='closing Studio'):
        """Protect the independent prompt even if the editor has no changes."""
        if self.busy:
            messagebox.showinfo('Interactive', 'Wait for the current command before closing Studio.',
                                parent=self.app.root)
            return False
        state = self.snapshot()
        if not any(state[1:]) or self.saved == state:
            return True
        choice = messagebox.askyesnocancel(
            'Save Interactive session?', f'Save your Interactive source and drafts before {action}?\n'
            'Yes saves a session file. No discards this work. Cancel returns to your session.',
            parent=self.app.root, default='cancel')
        return choice is False or (choice is True and self.save_session())

    def dispose(self, event):
        self.closed = True
        if not self.busy and self.session:
            self.session.close()

    def change_selection(self, event):
        """Commit both choices together only after the user accepts a restart."""
        choice = self.language.get(), self.target.get()
        if choice == self.selection:
            return
        # Tk already changed the selector. Save with the original language.
        self.language.set(self.selection[0])
        self.target.set(self.selection[1])
        if self.busy or not self.confirm_exit(f'switching to {choice[0]} on {choice[1]}'):
            return
        self.end_session()
        self.input.delete('1.0', 'end')
        self.input.edit_reset()
        self.input.configure(height=2)
        self.usb_status = 'Disconnected'
        self.selection = choice
        self.language.set(choice[0])
        self.target.set(choice[1])
        self.show_target()
        self.write(f'{choice[0]} · {choice[1]} — ready for input.\n')
        self.highlight()
        self.input.focus_set()

    def end_session(self):
        """Release the monitor and clear recall without touching unsent text."""
        if self.session:
            self.session.close()
            self.session = None
        self.offline_debug = False
        self.saved = None
        self.file_actions.pack_forget()
        self.review_saved.pack_forget()
        self.prompt.set('Ready')
        self.show_target()
        self.inspector.refresh()
        self.fit_toolbar()
        self.batch.clear()
        self.batch_fault = None
        self.history.clear()
        self.index = 0
        self.scratch = ''

    def edit_retry(self):
        if self.busy:
            return
        if not self.session or not self.session.file_fault or self.session.paused or self.session.broken:
            self.write('No editable file error. Check :pending.\n')
            return
        if self.input.get('1.0', 'end-1c').strip():
            self.write('Clear or submit the current input first.\n', True)
            return
        source = RetryEditor(self).result
        if source:
            self.file_command(':retry ' + source)

    def review_file(self):
        if self.busy:
            return
        if self.session and (self.session.loaded or self.session.file_stop or self.session.file_fault):
            FileReview(self)
        else:
            self.write('No pending file submissions.\n')

    def file_command(self, command):
        if self.busy:
            return
        if self.input.get('1.0', 'end-1c').strip():
            self.write('Clear or submit the current input first.\n', True)
            return
        self.input.delete('1.0', 'end')
        self.input.insert('1.0', command)
        self.submit()
        if (not self.busy and not command.startswith(':retry ')
                and self.input.get('1.0', 'end-1c') == command):
            self.input.delete('1.0', 'end')

    def load_source(self, debug=False):
        if self.busy:
            return
        session = self.session
        if self.batch or (session and (session.loaded or session.file_fault or session.paused
                                      or session.journal.draft)):
            self.write('Finish pending work before loading a file.\n', True)
            return
        folder = self.app.history.get('prompt_directory')
        path = filedialog.askopenfilename(
            parent=self, title=('Debug' if debug else 'Load') + ' trusted prompt source',
            initialdir=folder if isinstance(folder, str) else '',
            filetypes=[('Prompt source', '*.txt *.bas *.c'), ('All files', '*')])
        if path:
            self.app.history['prompt_directory'] = str(Path(path).parent)
            self.file_command((':debugfile ' if debug else ':load ') + path)

    def discard_file(self):
        if self.busy:
            return
        if not self.session or not (self.session.loaded or self.session.file_fault):
            self.write('No pending file submissions.\n')
            return
        if messagebox.askyesno('Discard remaining submissions?',
                              'Keep the current session and earlier effects. Discard pending file work?',
                              parent=self, default='no'):
            self.inspector.send(':discard')

    def reset(self):
        if self.busy:
            return
        if any(self.snapshot()[1:]):
            if not messagebox.askyesno(
                    'Reset Interactive', 'Discard this session and its history?', parent=self):
                return
        self.end_session()
        self.input.delete('1.0', 'end')
        self.input.edit_reset()
        self.write('Session reset. Select a language and target.\n')

    def write(self, text, error=False):
        self.output.configure(state='normal')
        if text and self.output.get('end-2c', 'end-1c') not in ('', '\n'):
            self.output.insert('end', '\n', ())
        self.output.insert('end', text, ('error',) if error else ())
        self.output.delete('1.0', 'end-2000lines')
        self.output.see('end')
        self.output.configure(state='disabled')

    def highlight(self, event=None):
        self.input.tag_remove('keyword', '1.0', 'end')
        words = ('(?i)\\b(print|dim|function|return|if|then|end|for|next|sub|as|integer)\\b'
                 if self.language.get() == 'BASIC' else
                 r'\b(int|float|double|unsigned|char|void|if|else|return|for|while|long)\b')
        for m in re.finditer(words, self.input.get('1.0', 'end-1c')):
            self.input.tag_add('keyword', f'1.0+{m.start()}c', f'1.0+{m.end()}c')

    def complete_command(self, event=None):
        import os
        prefix = self.input.get('1.0', 'end-1c')
        if not re.fullmatch(':[a-z]*', prefix):
            return None
        matches = [command for command in COMMANDS if command.startswith(prefix)]
        if len(matches) > 1:
            self.write('  '.join(matches) + '\n')
        if matches:
            self.input.replace('1.0', 'end-1c', os.path.commonprefix(matches))
            self.input.mark_set('insert', 'end-1c')
        else:
            self.write('No matching command. Try :help.\n')
        return 'break'

    def search_history(self, event=None):
        if not self.busy:
            query = simpledialog.askstring('Search history', 'Find accepted submissions:', parent=self)
            if query is not None:
                if self.session:
                    self.write(self.session.command(':history ' + query))
                else:
                    self.write('No submissions yet.\n')
        return 'break'

    def navigate(self, step):
        # Leave ordinary cursor movement to Tk inside a multiline entry.
        if '\n' in self.input.get('1.0', 'end-1c'):
            return None
        return self.recall(step)

    def recall(self, step):
        if not self.busy and self.history:
            if self.index == len(self.history):
                self.scratch = self.input.get('1.0', 'end-1c')
            self.index = min(len(self.history), max(0, self.index + step))
            self.input.delete('1.0', 'end')
            self.input.insert('1.0', self.history[self.index] if self.index < len(self.history)
                              else self.scratch)
            self.input.see('insert')
            self.highlight()
        return 'break'

    def clipboard_paste(self, event=None):
        """Use the native Tk paste for single blocks and edits in progress."""
        if self.busy:
            return 'break'
        session = self.session
        if (self.input.get('1.0', 'end-1c') or self.batch or
                (session and (session.journal.draft or session.paused or session.pause_next or session.loaded or session.file_fault))):
            return None
        try:
            source = self.clipboard_get()
            cells = paste_cells(self.language.get(), source)
        except (tk.TclError, SessionError, UnicodeError):
            return None
        if len(cells) < 2:
            return None
        self.paste_run(source=source)
        return 'break'

    def paste_run(self, retry=False, source=None):
        if self.busy:
            return
        if self.offline_debug:
            self.write('Cancel debug or submit a single expression first.\n', True)
            return
        if self.session and (self.session.loaded or self.session.file_fault):
            self.write("Resolve pending file work before pasting.\n", True)
            return
        if self.input.get('1.0', 'end-1c') or (self.session and (
                self.session.journal.draft or self.session.paused or self.session.pause_next)):
            self.write('Finish the current input or debug session before Paste and Run.\n', True)
            return
        try:
            if retry and not self.batch:
                self.write('No interrupted paste.\n')
                return
            if self.batch and not retry:
                self.write('Use Session → Recover paste before starting another batch.\n')
                return
            cells = self.batch if retry else paste_cells(
                self.language.get(), self.clipboard_get() if source is None else source)
        except (tk.TclError, SessionError, UnicodeError) as error:
            self.write(f'Cannot paste: {error}\n', True)
            return
        cells = PastePreview(self, cells, retry, offer_insert=source is not None).result
        if cells is PastePreview.INSERT:
            self.input.insert('1.0', source)
            self.highlight()
            return
        if cells is None:
            return
        if retry and self.batch_fault and self.session and not self.session.broken:
            self.session.retire(self.batch_fault)
            self.batch_fault = None
        if not cells:
            self.batch.clear()
            return
        if self.session and self.session.broken:
            self.write('Connection uncertain. Save and review the session before retrying.\n', True)
            return
        port = None
        if self.target.get() == 'Pico 2 (Hardware)' and not self.session:
            port = self.hardware_port()
            if not port:
                return
        self.batch = cells
        self.start_request(cells, port)

    def arm_offline(self, armed):
        """Record intent locally. Connecting can reset guest RAM."""
        self.offline_debug = armed
        self.inspector.controls()
        self.fit_toolbar()
        self.prompt.set('Debug next · disconnected' if armed else 'Ready · disconnected')
        self.write('Debug next armed · USB opens on connection or submission.\n'
                   if armed else 'Debug request cancelled.\n')

    def offline(self, text):
        """Resolve session queries without creating a serial connection."""
        verb = text.strip().split()[0]
        if self.session or 'Hardware' not in self.target.get() or not verb.startswith(':'):
            return False
        if text.strip() in (':debug', ':debug cancel'):
            self.input.delete('1.0', 'end')
            self.arm_offline(text.strip() == ':debug')
            return True
        if verb in (':board', ':load', ':debugfile'):
            return False
        answer = {':history': 'No submissions yet.', ':details': 'No runtime fault recorded',
                  ':vars': 'No declarations yet.', ':type': 'No declarations yet.',
                  ':export': 'Enter code before exporting a program.',
                  ':cancel': 'No pending block.'}.get(verb)
        if answer is None:
            answer = 'No active session.' if verb in COMMANDS else 'Unknown command. Try :help.'
        self.input.delete('1.0', 'end')
        self.write(f'>>> {text}\n{answer}\n')
        return True

    def submit(self, event=None):
        text = self.input.get('1.0', 'end-1c')
        if self.busy or not text.strip():
            return 'break'
        if text.strip() in (':reset', ':quit'):
            self.reset()
            return 'break'
        loading = text.strip().split()[0] in (':load', ':debugfile')
        if loading and self.batch:
            self.write('Recover the interrupted paste first.\n', True)
            return 'break'
        prepared = None
        fresh = False
        session = self.session
        if loading and not (session and (
                session.loaded or session.paused or session.file_fault or session.journal.draft)):
            verb, _, arg = text.strip().partition(' ')
            arg = arg.strip()
            if len(arg) >= 2 and arg[0] in ('"', "'") and arg[-1] == arg[0]:
                arg = arg[1:-1]
            if arg:
                try:
                    path = Path(arg).expanduser()
                    items, declarations = Session.prepare_source(path, self.language.get().lower())
                    prepared = PreparedLoad(path, verb == ':debugfile', items)
                except (OSError, ValueError, SessionError, RuntimeError) as error:
                    self.write('Error: ' + str(error) + '\n', True)
                    return 'break'
                conflicts = sorted(declarations.keys() & session.names.keys()) if session else []
                if conflicts:
                    choice = LoadConflict(self, conflicts).result
                    if not choice:
                        return 'break'
                    fresh = choice == 'fresh'
        if loading and 'Hardware' in self.target.get() and not messagebox.askyesno(
                'Load source on Pico 2?', text + '\nRun trusted source only. Device outputs can change.',
                parent=self, default='no'):
            return 'break'
        if self.session and text.strip() == ':skip' and not self.session.paused:
            name = self.session.failed_name()
            if name and not messagebox.askyesno(
                    'Skip initializer?', f'{name} will keep its current value, which may be zero. '
                    'Later lines may use it. Skip anyway?', parent=self, default='no'):
                self.input.delete('1.0', 'end')
                return 'break'
        if self.session and not self.session.paused:
            action = text.strip()
            retry = action.split()[0] == ':retry' and self.session.file_fault
            resume = action == ':resume' and self.session.loaded and not self.session.file_fault
            preview = (retry and action == ':retry') or (self.session.port and (retry or resume))
            if preview and not FileReview(self, action).result:
                if action in (':resume', ':retry'):
                    self.input.delete('1.0', 'end')
                    self.input.edit_reset()
                self.write('Cancelled. Pending file unchanged.\n')
                self.input.focus_set()
                return 'break'
        if text.strip() != ':help' and self.offline(text):
            return 'break'
        if text.strip() == ':help':
            self.input.delete('1.0', 'end')
            self.write('>>> :help\n' + HELP)
            return 'break'
        port = None
        if self.target.get() == 'Pico 2 (Hardware)' and not self.session:
            port = self.hardware_port()
            if not port:
                return 'break'
        if fresh:
            # Do not save the pending load command as a user draft.
            self.input.delete('1.0', 'end')
            if not self.confirm_exit('starting a fresh session'):
                self.input.insert('1.0', text)
                return 'break'
            port = session.port
            self.end_session()
        self.inspection = text if self.session and self.session.paused and not text.lstrip().startswith(':') else ''
        self.history.append(text)
        self.index = len(self.history)
        self.input.delete('1.0', 'end')
        self.input.edit_reset()
        self.input.configure(height=2)
        self.write(('... ' if self.session and self.session.journal.draft else '>>> ') + text + '\n')
        self.start_request(prepared or text, port)
        return 'break'

    def start_request(self, text, port):
        target = {'Desktop VM': 'desktop', 'Pico 2 (Simulator)': 'sim',
                  'Pico 2 (Hardware)': 'usb'}[self.target.get()]
        self.prompt.set('Connecting…' if port else 'Pending…')
        self.busy = True
        if target == 'usb':
            self.show_target()
        self.inspector.controls()
        for widget in [*self.selectors, self.input, self.reset_button, self.file_button, self.send]:
            widget.configure(state='disabled')
        self.read_variables = self.app.history.get("prompt_variables") is True
        threading.Thread(target=self.execute, args=(self.language.get().lower(), target, text, port),
                         daemon=True).start()
        self.after(20, self.receive)

    def execute(self, language, target, text, port):
        diagnostic = ''
        output = []
        index = -1
        before_request = len(self.session.journal.cells) if self.session else 0
        was_paused = bool(self.session and self.session.paused)
        try:
            if not self.session:
                self.session = Session(language, target, port)
                if self.offline_debug:
                    self.session.pause_next = True
                    self.offline_debug = False
            if isinstance(text, PreparedLoad):
                answer = self.session.load_file(text.path, text.debug, text.items)
            elif isinstance(text, list):
                if self.session.loaded:
                    raise SessionError('Finish the paused file with :resume first.')
                for index, cell in self.session.execution_queue(text):
                    output.append('>>> ' + cell + '\n')
                    before = len(self.session.journal.cells)
                    try:
                        output.append(self.session.submit(cell))
                    except Exception:
                        if len(self.session.journal.cells) > before or self.session.broken:
                            self.batch_fault = before + 1
                        raise
                    if self.session.paused:
                        output.append(f'Batch stopped at breakpoint. {len(text)-index-1} unsubmitted.\n')
                        break
                answer = ''.join(output)
            elif isinstance(text, dict):
                session = self.session
                session.journal.draft.extend(text['draft'])
                rows = files.review_rows(text['cells'], (), text.get('held', {}))
                for i, (cell, reason) in enumerate(rows):
                    if reason:
                        session.hold(cell, reason)
                        continue
                    output.append('>>> ' + cell + '\n')
                    count = len(session.journal.cells)
                    try:
                        output.append(session.submit(cell))
                    except Exception:
                        if len(session.journal.cells) == count and not session.broken:
                            session.hold(cell, 'rejected')
                        for later, reason in rows[i+1:]:
                            session.hold(later, reason or 'unsubmitted')
                        output.append('Replay stopped. Remaining source kept for Review and replay.\n')
                        raise
                answer = ''.join(output) + 'Session restored.\n'
            else:
                answer = self.session.line(text) if text is not None else ""
        except Exception as exc:
            answer = ''.join(output) + (exc.output if isinstance(exc, SessionError) else '')
            diagnostic = 'Error: ' + str(exc) + '\n'
        board = ''
        if target == 'sim' and self.session:
            try:
                board = self.session.command(':board').strip()
            except Exception:
                board = 'Simulator unavailable'
        submitted = text[:index+1] if isinstance(text, list) and self.session else []
        if submitted and diagnostic:
            diagnostic += f'Paste stopped at {len(submitted)} of {len(text)}. Earlier effects remain.\n'
        current, values = None, ''
        if self.session and self.session.paused:
            try:
                pc, _ = self.session.position()
                current = self.session.locations.get(pc)
                values = self.session.frame_summary()
            except Exception as exc:
                values = str(exc)
        state = ''
        if self.session:
            count = len(self.session.journal.cells)
            if self.session.broken or self.session.peer.closed:
                state = 'Interrupted · save your work and reconnect or reset'
            elif self.session.paused:
                state = 'Paused'
            elif diagnostic and count in self.session.faults and (count > before_request or was_paused):
                state = 'Faulted · :details or Session → Review and replay'
            elif diagnostic:
                state = 'Rejected · check the transcript'
            elif count > before_request:
                state = 'Completed · ready'
        rows = list(self.session.variable_rows()) if self.session and self.read_variables else []
        self.responses.put((state, answer, diagnostic, (('edited' if text['edited'] else 'original') if isinstance(text, dict) else None), board, current, values, submitted, rows))
        if self.closed and self.session:
            self.session.close()

    def receive(self):
        try:
            state, answer, diagnostic, replay, board, current, values, submitted, rows = self.responses.get_nowait()
        except queue.Empty:
            if self.session and self.session.phase:
                self.prompt.set(self.session.phase)
            self.after(20, self.receive)
            return
        self.busy = False
        self.prompt.set('Continue block · :cancel to discard' if self.session and
                        self.session.journal.draft else state or 'Ready')
        if 'Hardware' in self.target.get():
            self.usb_status = ('Monitor incompatible' if 'Update monitor UF2 for CELL1' in diagnostic
                               else 'Disconnected')
        self.show_target(board)
        self.inspector.refresh(current, values, rows)
        self.fit_toolbar()
        if self.batch and (submitted or not self.session):
            if submitted:
                self.batch = self.batch[len(submitted)-int(bool(diagnostic)):]
            if self.batch:
                diagnostic += 'Session → Recover paste to edit, retry or skip the first remaining row.\n'
        for button in self.queue_buttons.values():
            button.pack_forget()
        if self.session and (self.session.loaded or self.session.file_fault or self.session.file_stop):
            if not self.session.paused and not self.session.broken:
                actions = ('edit', ':retry', ':skip') if self.session.file_fault else (':resume',)
                for command in actions:
                    self.queue_buttons[command].pack(side='left')
            self.discard_button.configure(state='normal' if self.session.loaded or self.session.file_fault
                                          else 'disabled')
            self.file_actions.pack(side='bottom', fill='x', before=self.input)
        else:
            self.file_actions.pack_forget()
        self.review_saved.pack_forget()
        if self.session and self.session.held and not (
                self.session.loaded or self.session.file_fault or self.session.file_stop or
                self.session.paused or self.session.broken or self.batch):
            self.review_saved.pack(side='bottom', anchor='w', before=self.input)
            if replay:
                count = sum(map(len, self.session.held.values()))
                answer += (f'Inactive saved rows · {count}. Use Review and replay… to select rows. '
                           'Replay starts from the beginning. :resume only continues a live file.\n')
        if self.session and self.session.loaded and not self.session.paused:
            self.prompt.set(f'{len(self.session.loaded)} remaining · :resume to run the rest of the file')
        if self.session and self.session.file_fault:
            status = 'File rejected' if self.session.file_fault[0] is None else 'File fault'
            self.prompt.set(status + ' · :pending · :retry · :skip')
        elif state.startswith(('Interrupted', 'Faulted')):
            self.prompt.set(state)
        if submitted:
            self.history.extend(submitted)
            self.index = len(self.history)
        if replay and self.session:
            self.history = list(self.session.journal.cells)
            self.index = len(self.history)
            if not diagnostic and replay == "original":
                self.saved = self.snapshot()
        self.write(answer)
        if diagnostic:
            self.write(diagnostic, error=True)
            if getattr(self, 'inspection', '') and not self.input.get('1.0', 'end-1c'):
                self.input.configure(state='normal')
                self.input.insert('1.0', self.inspection)
                self.input.tag_add('sel', '1.0', 'end-1c')
        self.inspection = ''
        for box in self.selectors:
            box.configure(state='readonly')
        for widget in (self.input, self.send, self.file_button, self.reset_button):
            widget.configure(state='normal')
        if self.winfo_viewable():
            self.input.focus_set()

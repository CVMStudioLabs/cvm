"""CVM Studio desktop editor for desktop VM and simulator projects."""
from cvmproject import CAPABILITIES, SOURCE_FILTER
from pathlib import Path
import gc
import queue
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk
from tkinter import font as tkfont

import studio_help
import studio_monitor
import studio_tabs
from studio_explorer import Explorer
from studio_layout import Layout
from studio_welcome import Welcome
import studio_commands
import studio_workspace as workspace
import studio_editing as editing
from studio_editor import Editor
from studio_job import Job
from studio_oled import Display, unpack_pages
from studio_export import Export
from studio_debug import Inspector
from studio_code import Code
from studio_sim import Instruments, PicoIndicator
from studio_session import EXAMPLES, OLED_EXAMPLES, Session, create, new_project
from studio_settings import Wizard, Settings, scroll_body, WORKSPACE_TARGETS, USB_TARGET, load_theme, target_name


from studio_documents import FileCommands


class Desktop(FileCommands):
    def __init__(self, root, theme=None, fixed_theme=False):
        self.prefs = workspace.preferences()
        self.base_theme = theme or load_theme()
        self.fixed_theme = fixed_theme
        self.theme = self.base_theme
        self.paths = []
        self.root = root
        self.last_source = None
        self.session = self.job = None
        self.cleared_points = None
        self.after_debug = None
        self.completed_debug = self.halted_debug = False
        self.usb_port = self.usb_serial = None
        self.editors = []
        self.messages = queue.Queue(maxsize=256)
        self.paused = self.closing = self.ready = False
        self.live = False
        self.locals = []
        self.status = tk.StringVar(value='Create a file, open a project or choose an example')
        self.board = tk.StringVar()
        self.mode = tk.StringVar()
        self.clock = tk.StringVar(value='Waiting for a session')
        self.project = tk.StringVar(value='No project open')
        self.temp = tk.StringVar(value='23')
        self.mono = tkfont.nametofont('TkFixedFont').copy()
        if self.prefs['family']:
            self.mono.configure(family=self.prefs['family'])
        self.mono.configure(size=self.prefs['size'] or self.theme['font_size'])
        root.title('CVM Studio')
        from cvmproject import SDK
        icon = SDK/'themes/studio.png'
        if icon.is_file() and sys.platform != 'darwin':
            self.icon = tk.PhotoImage(file=str(icon))
            root.iconphoto(True, self.icon)
        self.history = workspace.read_state(workspace.user_directory()/'windows.json')
        self.window = workspace.WindowSize(root, self.history)
        root.protocol('WM_DELETE_WINDOW', self.close)
        self.paths = workspace.recent_projects(self.history)
        self.file_paths = workspace.paths(self.history.get('recent_files'))
        self.widgets()
        self.recent_menu()
        root.after(30, self.poll)
        root.after(5000, lambda: editing.checkpoint(self))

    def widgets(self):
        root = self.root
        root.configure(bg=self.theme['border'])
        style = ttk.Style()
        style.theme_use('clam')
        style.configure('.', background=self.theme['background'], foreground=self.theme['text'])
        style.configure('.', fieldbackground=self.theme['panel'], insertcolor=self.theme['text'], bordercolor=self.theme['border'])
        style.map('TCombobox', fieldbackground=[('readonly', self.theme['panel'])],
                  foreground=[('readonly', self.theme['text'])])
        root.option_add('*TCombobox*Listbox.background', self.theme['panel'])
        root.option_add('*TCombobox*Listbox.foreground', self.theme['text'])
        style.configure('TButton', padding=(9, 6), relief='flat', background=self.theme['panel'])
        style.map('TButton', background=[('active', self.theme['hover'])])
        style.configure('Run.TButton', foreground=self.theme['button_text'], background=self.theme['accent'])
        style.map('Run.TButton', background=[('disabled', self.theme['panel']),
                                             ('active', self.theme['accent_hover'])])
        style.configure('TNotebook', borderwidth=0, background=self.theme['panel'])
        style.configure('TNotebook.Tab', padding=(5, 6), background=self.theme['panel'])
        style.map('TNotebook.Tab', background=[('selected', self.theme['background'])],
                  foreground=[('selected', self.theme['accent'])])
        self.workbench = ttk.Frame(root)
        self.editor_header = top = tk.Frame(self.workbench, bg=self.theme['header'])
        top.pack(fill='x')
        tk.Label(top, text='CVM  /  STUDIO', font=('TkDefaultFont', 13, 'bold'),
                 fg=self.theme['header_accent'], bg=self.theme['header'], padx=17, pady=11).pack(side='left')
        self.selectors = []
        for label, variable, choices in [('Build type', self.mode, ('Debug', 'Release')),
                                         ('Editor target', self.board, tuple(WORKSPACE_TARGETS))]:
            box = ttk.Combobox(top, state='disabled', values=choices, textvariable=variable,
                               width=max(map(len, choices)) + 1)
            box.pack(side='right', padx=(5, 12))
            box.bind('<<ComboboxSelected>>', self.configure)
            self.selectors.append(box)
            tk.Label(top, text=label, fg=self.theme['header_accent'], bg=self.theme['header']).pack(side='right')
        tk.Label(top, textvariable=self.project, fg=self.theme['header_text'], bg=self.theme['header']).pack(side='left', padx=12)
        self.tools = tools = ttk.Frame(self.workbench, padding=(9, 8))
        tools.pack(fill='x')
        self.buttons = {}
        for name, callback in [('New', self.request_file), ('Open', self.open), ('Save', self.save_file),
                               ('Build', lambda: self.start('build')),
                               ('Run', lambda: self.start('run')),
                               ('Debug', self.request_debug),
                               ('Stop', self.stop), ('Continue', lambda: self.inspector.resume()),
                               ('Next', lambda: self.send('next')),
                               ('Step', lambda: self.send('step'))]:
            if name in ('Build', 'Continue'):
                ttk.Separator(tools, orient='vertical').pack(side='left', fill='y', padx=5)
            label = workspace.ACTION_LABELS.get(name, name)
            button = ttk.Button(tools, text=label, width=len(label)+2, command=callback,
                                style='Run.TButton' if name == 'Run' else 'TButton')
            button.pack(side='left', padx=2)
            self.buttons[name] = button
        # Preserve the full action labels when the system font is large.
        preferred = sum(b.winfo_reqwidth() + 4 for b in self.buttons.values()) + 44

        def fit_toolbar(event):
            compact = event.width < preferred
            for label, button in self.buttons.items():
                button.configure(width=0 if compact else len(button.cget("text"))+2,
                                 padding=(4 if compact else 9, 6))

        tools.bind('<Configure>', fit_toolbar)
        self.bottom = bottom = tk.Frame(self.workbench, bg=self.theme['header'])
        bottom.pack(side='bottom', fill='x')
        self.location = tk.StringVar()
        tk.Label(bottom, textvariable=self.location, bg=self.theme['header'],
                 fg=self.theme['header_text'], padx=6).pack(side='right')
        tk.Label(bottom, textvariable=self.status, anchor='w', bg=self.theme['header'], fg=self.theme['header_text'],
                 padx=12, pady=5).pack(side='left', expand=True, fill='x')
        self.layout = ttk.Panedwindow(self.workbench, orient='horizontal')
        self.layout.pack(fill='both', expand=True)
        self.side = side = ttk.Frame(self.layout, padding=8)
        self.layout.add(side, weight=0)
        self.file_heading = self.heading(side, 'OPEN FILES')
        self.files = tk.Listbox(side, width=16, height=4, relief='flat', fg=self.theme['text'],
                                bg=self.theme['background'], selectforeground=self.theme['button_text'],
                                selectbackground=self.theme['accent'], activestyle='none', exportselection=False)
        self.files.pack(fill='x', pady=(0, 15))
        self.files.bind('<<ListboxSelect>>', self.switch_file)
        self.input_button = ttk.Button(side, text='Program input…', command=self.program_input)
        self.project_tools = ttk.Frame(side)
        self.project_settings = ttk.Button(self.project_tools, text='Project settings…', command=self.preferences)
        self.project_settings.pack(fill='x', pady=3)
        self.explorer = Explorer(self, side)
        self.simulator()
        self.host = ttk.Frame(self.target_body)
        self.heading(self.host, 'DESKTOP VM')
        ttk.Label(self.host, text='Program input  /  stdin').pack(anchor='w')
        self.stdin = tk.Text(self.host, width=26, height=8, font=self.mono, bg=self.theme['panel'],
                             fg=self.theme['text'], insertbackground=self.theme['text'], relief='flat', padx=6, pady=5)
        self.stdin.pack(fill='x', pady=6)
        ttk.Label(self.host, text='Used on Run and Debug.\nPreloaded input takes priority.',
                  foreground=self.theme['muted']).pack(anchor='w', pady=5)
        self.allow_files = tk.BooleanVar()
        ttk.Checkbutton(self.host, text='Allow host file access', variable=self.allow_files,
                        command=self.confirm_files).pack(anchor='w')
        self.live_mode = tk.BooleanVar()
        ttk.Checkbutton(self.host, text='Interactive input (Run and Debug)', variable=self.live_mode).pack(anchor='w')
        ttk.Label(self.host, text='Program arguments').pack(anchor='w')
        self.arguments = ttk.Entry(self.host)
        self.arguments.pack(fill='x')
        self.center = center = ttk.Panedwindow(self.layout, orient='vertical')
        self.layout.add(center, weight=1)
        self.layout.add(self.right, weight=0)
        self.tabs = ttk.Notebook(center)
        center.add(self.tabs, weight=4)
        studio_tabs.install(self)
        self.tabs.bind('<<NotebookTabChanged>>', self.tab_changed)
        self.no_tabs = ttk.Frame(self.tabs, padding=16)
        ttk.Button(self.no_tabs, text='Open a project member…', command=self.tree).pack(anchor='w')
        self.lower = lower = ttk.Frame(center)
        center.add(lower, weight=1)
        self.entry = ttk.Entry(lower)
        self.entry.bind('<Return>', self.command)
        self.entry.pack(side='bottom', fill='x', padx=5, pady=4)
        self.logs = ttk.Notebook(lower)
        self.logs.pack(fill='both', expand=True)
        self.views = {}
        for name in ('Console', 'Build', 'Debugger', 'Stderr', 'Check'):
            view = tk.Text(self.logs, height=8, width=40, state='disabled', wrap='word',
                           bg=self.theme['console'], fg=self.theme['console_text'], relief='flat', font=self.mono,
                           padx=10, pady=6)
            self.logs.add(view, text=name)
            self.views[name] = view
        self.views['Build'].bind('<Double-1>', self.next_error)
        self.problems = ttk.Frame(self.logs)
        details = ttk.Frame(self.problems)
        details.pack(side='bottom', fill='x')
        self.copy_issue = ttk.Button(details, text='Copy diagnostic', command=self.copy_problem,
                                     state='disabled')
        self.copy_issue.pack(side='right', padx=3)
        self.problem_text = tk.Text(details, height=3, width=1, wrap='word', state='disabled',
                                    font='TkDefaultFont', relief='flat')
        scroll = ttk.Scrollbar(details, command=self.problem_text.yview)
        scroll.pack(side='right', fill='y')
        self.problem_text.configure(yscrollcommand=scroll.set)
        self.problem_text.pack(fill='x', expand=True)
        self.problem_tree = ttk.Treeview(self.problems, columns=('line', 'message'), height=3,
                                         selectmode='browse')
        self.problem_tree.pack(fill='both', expand=True)
        self.problem_tree.bind('<<TreeviewSelect>>', self.describe_problem)
        self.problem_tree.heading('#0', text='File')
        self.problem_tree.heading('line', text='Line:Col')
        self.problem_tree.column('line', width=88, stretch=False)
        self.problem_tree.heading('message', text='Diagnostic')
        self.problem_tree.bind('<Double-1>', self.problem)
        self.problem_tree.bind('<Return>', self.problem)
        self.logs.add(self.problems, text='Problems')
        keys = self.prefs['keys']
        def dispatch(action):
            # Tk's global F10 binding otherwise grabs the mouse for the menu.
            def invoke(event):
                action()
                return 'break'
            return invoke

        for name, key in keys.items():
            action = self.next_error if name == 'Next error' else self.buttons[name].invoke
            if name == 'Run':
                action = lambda: self.buttons['Continue' if self.ready and not self.halted_debug else 'Run'].invoke()
            root.bind('<%s>' % key, dispatch(action))
        mod = 'Command' if sys.platform == 'darwin' else 'Control'
        self.search = ''
        self.findbar = editing.FindBar(self)
        menu = tk.Menu(root, tearoff=False)
        root.configure(menu=menu)

        def submenu(parent, title):
            child = tk.Menu(parent, tearoff=False)
            parent.add_cascade(label=title, menu=child)
            return child

        def command(parent, title, callback, key=''):
            parent.add_command(label=title, command=callback, accelerator=key)

        primary = 'Cmd+' if sys.platform == 'darwin' else 'Ctrl+'
        self.menus = {title: submenu(menu, title) for title in
                      ('File', 'Edit', 'View', 'Project', 'Build')}
        file, source, view, project, build = self.menus.values()
        command(file, 'New file', self.request_file, primary+'N')
        if 'basic' in EXAMPLES:
            command(file, 'New BASIC file', lambda: self.request_file('.bas'))
        command(file, 'New header file', lambda: self.request_file('.h'))
        command(file, 'Open file…', self.open, primary+'O')
        self.recent = submenu(file, 'Open recent')
        examples = submenu(file, 'Open examples')
        for category, names in [('Desktop VM', ('desktop', 'resistor', 'parts', 'maze')),
                                ('BASIC', tuple(k for k in EXAMPLES if k.startswith('basic'))),
                                ('Getting started', ('hello', 'counter')),
                                ('Displays', ('graphics', 'readout', 'canvas', 'bars', 'gauge',
                                              'dashboard', 'ssd1306', 'thermometer')),
                                ('Sensors', ('tmp102', 'weather', 'emc2101')),
                                ('GPIO and timing', ('led', 'blink', 'timer', 'events'))]:
            if not names:
                continue
            group = submenu(examples, category)
            for name in names:
                if name not in EXAMPLES:
                    continue
                title, example_path = EXAMPLES[name][:2]
                label = (f'{title} ({Path(example_path).name})' if name in OLED_EXAMPLES
                         else name + '    ' + title)
                command(group, label, lambda n=name: self.example(n))
        file.add_separator()
        command(file, 'Close file', self.close_files, primary+'W')
        command(file, 'Close all files', lambda: self.close_files('all'))
        file.add_separator()
        command(file, 'Save', self.save_file, primary+'S')
        command(file, 'Save as…', self.save_as, primary+'Shift+S')
        command(file, 'Save all', self.save)
        file.add_separator()
        command(file, 'Compare with disk…', lambda: editing.compare_disk(self))
        command(file, 'Reload from disk', lambda: editing.reload_file(self))
        file.add_separator()
        if sys.platform != 'darwin':
            command(file, 'Preferences…', lambda: workspace.Preferences(self))
            file.add_separator()
            command(file, 'Quit', self.close, primary+'Q')
        else:
            file.delete('end')
        for name, key in [('Undo', 'Z'), ('Redo', 'Shift+Z' if sys.platform == 'darwin' else 'Y')]:
            command(source, name, lambda n=name: self.edit(n), primary+key)
        source.add_separator()
        for name, key in [('Cut', 'X'), ('Copy', 'C'), ('Paste', 'V'),
                          ('Delete', ''), ('SelectAll', 'A')]:
            command(source, 'Select all' if name == 'SelectAll' else name,
                    lambda n=name: self.edit(n), primary+key if key else '')
        source.add_separator()
        command(source, 'Find…', self.find, primary+'F')
        command(source, 'Find next', lambda: self.find_match(1), '' if 'F3' in keys.values() else 'F3')
        command(source, 'Find previous', lambda: self.find_match(-1), 'Shift+F3')
        command(source, 'Find in files…', lambda: self.replace_dialog(entire=True), primary+'Shift+F')
        command(source, 'Search and replace…', self.replace_dialog, primary+'H')
        command(source, 'Go to line…', self.goto, primary+'G')
        source.add_separator()
        command(project, 'New project…', lambda: self.change_project(lambda: Wizard(self)))
        command(project, 'Open project…', self.open_project, primary+'Shift+O')
        self.recent_projects = submenu(project, 'Open recent project')
        command(project, 'Close project', lambda: self.change_project(self.close_project))
        project.add_separator()
        command(build, 'Check buffers', lambda: self.code.request())
        build.add_separator()
        command(build, 'Build', self.buttons['Build'].invoke, keys['Build'])
        command(build, 'Rebuild', lambda: self.start('rebuild'))
        command(build, 'Clean', lambda: self.start('clean'))
        command(build, 'Build standalone executable…', lambda: self.start('export'))
        build.add_separator()
        for name in ('Run', 'Stop'):
            command(build, name, self.buttons[name].invoke, keys[name])
        command(build, 'Run current file', lambda: self.start('run', current=True))
        build.add_separator()
        command(build, 'Install application…', lambda: studio_monitor.install(self))
        command(build, 'Install and run…', lambda: studio_monitor.install(self, run=True))
        command(build, 'Manage installed applications…', lambda: studio_monitor.show(self, usb=True))
        command(build, 'Pico 2 USB port…', lambda: studio_monitor.change_port(self))
        command(build, 'Hardware Device Monitor…', lambda: studio_monitor.show(self, usb=True))
        build.add_separator()
        command(build, 'Next diagnostic', self.next_error, keys['Next error'])
        command(build, 'Previous diagnostic', lambda: self.next_error(direction=-1), 'Shift+F8')
        build.add_separator()
        self.build_choices = {}
        for label, var, choices in [('Build type', self.mode, ('Debug', 'Release')),
                                    ('Target', self.board, WORKSPACE_TARGETS)]:
            sub = submenu(build, label)
            self.build_choices[label] = sub
            for value in choices:
                sub.add_radiobutton(label=value, variable=var, value=value, command=self.configure)
        # Text class bindings on X11 edit the buffer before toplevel bindings.
        def shortcut(action):
            def invoke(event):
                action()
                return 'break'
            return invoke

        self.shortcuts = {
            '<%s-%s>' % (mod, key): shortcut(action)
            for key, action in [('n', self.request_file), ('q', self.close),
                                ('Shift-F', lambda: self.replace_dialog(entire=True)), ('w', self.close_files),
                                ('Shift-O', self.open_project), ('Shift-S', self.save_as),
                                ('o', self.buttons['Open'].invoke),
                                ('s', self.buttons['Save'].invoke),
                                ('h', self.replace_dialog), ('f', self.find), ('g', self.goto)]
        }
        for event, handler in self.shortcuts.items():
            root.bind(event, handler)
        for widget in (self.stdin, self.arguments, self.entry):
            for event, handler in self.shortcuts.items():
                widget.bind(event, handler)
        for label,mode in [('Indent','indent'),('Unindent','unindent'),('Toggle comment','comment'),
                           ('Trim trailing spaces','trim')]:
            source.add_command(label=label,command=lambda m=mode:editing.transform(self,m))
        endings = submenu(source, 'Line endings')
        for mode in ('LF', 'CRLF'):
            command(endings, mode, lambda m=mode: editing.transform(self, m))
        source.add_separator()
        bookmarks = submenu(source, 'Bookmarks')
        command(bookmarks, 'Toggle bookmark', lambda: self.bookmark(True))
        command(bookmarks, 'Next bookmark', lambda: self.bookmark(False))
        self.code = Code(self, source)
        files = project
        for label, action in [('New file…', 'create'), ('Add existing file…', 'add'),
                              ('Rename current file…', 'rename'), ('Remove from project…', 'remove')]:
            files.add_command(label=label, command=lambda a=action: self.manage(a))
        command(project, 'Add current file', lambda: self.manage('current'))
        files.add_separator()
        command(project, 'Create project from file…', self.convert_file)
        command(project, 'Project tree…', self.tree)
        command(project, 'Project settings…', self.preferences)
        from studio_settings import share_configuration
        command(project, 'Save shared project configuration…', lambda: share_configuration(self))
        self.inspector = Inspector(self, menu)
        self.panes = Layout(self)
        self.visibility = {}
        for label, widget in [('Toolbar', tools), ('Status bar', bottom),
                              ('Project sidebar', self.side), ('Target and locals', self.right),
                              ('Output panel', lower)]:
            var = self.visibility[widget] = tk.BooleanVar(value=True)
            view.add_checkbutton(label=label, variable=var, command=lambda w=widget: self.panes.change(w))
        view.add_separator()
        command(view, 'Program input…', self.program_input)
        self.instruments = Instruments(self, view)
        console = submenu(view, 'Console')
        for label, action in [('Load stdin…', 'load'), ('Send EOF', 'eof'),
                              ('Clear', 'clear'), ('Copy', 'copy'), ('Save as…', 'save')]:
            console.add_command(label=label, command=lambda a=action: self.console_action(a))
        for name in ('Console', 'Stderr'):
            studio_commands.popup(self.views[name], console)
        from studio_interactive import Interactive
        self.interactive = Interactive(self)
        self.logs.add(self.interactive, text='Interactive')
        self.logs.hide(self.interactive)
        output = tk.Menu(view, tearoff=False)
        view.add_cascade(label='Output', menu=output)
        for page in self.logs.tabs():
            output.add_command(label=self.logs.tab(page, 'text'), command=lambda p=page: self.interactive.open() if p == str(self.interactive) else self.show_output(p))
        view.add_separator()
        command(view, 'Next file', lambda: self.cycle(1), 'Ctrl+Tab')
        command(view, 'Previous file', lambda: self.cycle(-1), 'Ctrl+Shift+Tab')
        developer = self.menus['Developer Tools'] = submenu(menu, 'Developer Tools')
        command(developer, 'Simulated Device Monitor…', lambda: studio_monitor.show(self))
        studio_help.install(self, menu)
        studio_commands.install(self, primary, mod)
        self.welcome = Welcome(self, examples)
        self.welcome.pack(fill='both', expand=True)
        self.output_mode()
        self.controls()

    def program_input(self):
        if not self.job and self.session and (not self.session.project or self.session.plan.desktop):
            if not self.visible(self.right):
                self.panes.change(self.right)
            self.target_body.master.yview_moveto(0)
            self.stdin.focus_set()

    def visible(self, panel):
        if panel in (self.tools, self.bottom):
            return bool(panel.winfo_manager())
        parent = self.center if panel == self.lower else self.layout
        return str(panel) in parent.panes()

    def output_mode(self, debugging=False):
        # Hide rather than destroy pages so View can reopen the complete transcript.
        names = {'Console', 'Build', 'Problems'}
        if debugging:
            names = {'Console', 'Debugger', 'Stack', 'Breakpoints', 'Watches'}
            if not self.session.plan.desktop and not self.job.port:
                names.add('Inputs')
        if self.views['Stderr'].compare('end-1c', '>', '1.0'):
            names.add('Stderr')
        if self.interactive.opened:
            names.add('Interactive')
        for page in self.logs.tabs():
            if self.logs.tab(page, 'text') in names:
                self.logs.add(page)
            else:
                self.logs.hide(page)

    def show_output(self, page):
        if str(page) == str(self.inspector.points):
            self.list_points()
        self.logs.add(page)
        if not self.visible(self.lower):
            self.toggle_panel(self.lower)
        self.logs.select(page)

    def toggle_panel(self, panel):
        if panel == self.lower:
            if self.visible(panel):
                self.center.forget(panel)
            else:
                self.center.add(panel, weight=1)
            return
        if panel in (self.tools, self.bottom):
            if self.visible(panel):
                panel.pack_forget()
            else:
                panel.pack(side='bottom' if panel == self.bottom else 'top', fill='x', before=self.layout)
            return
        if str(panel) in self.layout.panes():
            self.layout.forget(panel)
        else:
            self.layout.insert(0 if panel == self.side else 'end', panel, weight=0)

    def restore_panels(self, panels):
        for key, widget in [('project', self.side), ('target', self.right)]:
            width = panels.get(key)
            if type(width) is not int or width < 0:
                continue
            if bool(width) != (str(widget) in self.layout.panes()):
                self.toggle_panel(widget)
        self.root.update_idletasks()
        total = self.layout.winfo_width()
        for key, widget in [('project', self.side), ('target', self.right)]:
            width = panels.get(key)
            if type(width) is int and width > 0:
                width = min(max(100, width), total // 3)
                if widget == self.side:
                    self.layout.sashpos(0, width)
                else:
                    self.layout.sashpos(len(self.layout.panes())-2, total-width)

    def heading(self, parent, text):
        heading = ttk.Label(parent, text=text, foreground=self.theme['muted'], font=('TkDefaultFont', 9, 'bold'))
        heading.pack(anchor='w', pady=(5, 9))
        return heading

    def simulator(self):
        self.right = ttk.Frame(self.layout, padding=8)
        self.target_view = ttk.Frame(self.right)
        self.target_view.pack(fill='both', expand=True)
        self.target_body = scroll_body(self.target_view, self.theme['background'], 264, 300)
        self.sim = panel = ttk.Frame(self.target_body)
        panel.pack(fill='x')
        self.board_heading = self.heading(panel, 'SIMULATOR')
        self.clock_label = ttk.Label(panel, textvariable=self.clock, wraplength=240)
        self.advanced = tk.BooleanVar(value=False)
        self.advanced_toggle = ttk.Checkbutton(panel, text='Advanced simulator controls',
                                              variable=self.advanced, command=self.show_advanced)
        self.led = tk.Label(panel, text='●', foreground=self.theme['muted'], background=self.theme['background'])
        self.led.place(relx=1.0, y=0, anchor='ne')
        self.devices = ttk.Label(panel, foreground=self.theme['accent'])
        self.devices.pack(anchor='w', pady=5)
        self.realtime = tk.BooleanVar(value=False)
        self.pace = ttk.Checkbutton(panel, text='Real-time delays (Run)', variable=self.realtime)
        self.hardware = ttk.Frame(panel)
        self.board_summary = tk.StringVar()
        ttk.Label(self.hardware, textvariable=self.board_summary, wraplength=230).pack(anchor='w')
        self.install_button = ttk.Button(self.hardware, text='Install…', command=lambda: studio_monitor.install(self))
        self.install_button.pack(anchor='w', pady=2)
        self.manage_button = ttk.Button(self.hardware, text='Manage applications…',
                                 command=lambda: studio_monitor.show(self, usb=True))
        self.manage_button.pack(anchor='w', pady=4)
        self.oled = tk.Canvas(panel, width=256, height=128, bg=self.theme['display'],
                              highlightthickness=0)
        self.oled.pack(pady=6)
        self.canvas_view = Display(self.root)
        self.canvas_view.zoom.set('Fit')
        self.canvas_button = ttk.Button(panel, text='Inspect framebuffer…', command=self.canvas_view.open)
        self.panel_view = Display(self.root)
        self.oled_tools = ttk.Frame(panel)
        ttk.Label(self.oled_tools, textvariable=self.panel_view.caption).pack()
        ttk.Button(self.oled_tools, text='Expand OLED…', command=self.panel_view.open).pack()
        self.pico_indicator = PicoIndicator(panel, self.theme['background'])
        self.pixels(b'')
        self.temp_row = row = ttk.Frame(panel)
        self.sensor = ttk.Label(row, text='Temp °C')
        self.sensor.pack(side='left')
        self.spin = ttk.Spinbox(row, from_=-64, to=127, width=9, textvariable=self.temp)
        self.spin.pack(side='left', padx=6)
        self.apply = ttk.Button(row, text='Apply', width=6, command=self.temperature)
        self.apply.pack(side='left')
        self.event = ttk.Button(panel, text='User button · send A',
                                command=lambda: self.send('event 1 2 65'))
        self.event.pack(fill='x', pady=4)
        self.locals_panel = panel = ttk.Frame(self.right)
        self.heading(panel, 'LOCALS  /  ARGUMENTS')
        vertical = ttk.Scrollbar(panel)
        vertical.pack(side='right', fill='y')
        horizontal = ttk.Scrollbar(panel, orient='horizontal')
        horizontal.pack(side='bottom', fill='x')
        self.values = tk.Listbox(panel, width=24, height=4, yscrollcommand=vertical.set,
                                 xscrollcommand=horizontal.set, font=self.mono, bg=self.theme['panel'],
                                 fg=self.theme['text'], relief='flat')
        vertical.configure(command=self.values.yview)
        horizontal.configure(command=self.values.xview)
        self.values.pack(fill='both', expand=True)

    def instrument(self, key, value):
        if key == 'gpio_input':
            self.instruments.mask = int(value)
        elif key == 'input':
            self.instruments.update(value)
            if value.startswith('0x48 temperature16 '):
                self.temp.set('%.8g' % (int(value.split()[2]) / 16))
        elif key == 'temperature' and 'tmp102' not in self.session.plan.devices:
            self.temp.set(value)
        elif key == 'oled':
            self.pixels(bytes.fromhex(value))
        elif key == 'oled_idle':
            self.pixels(b'')
        elif key == 'led':
            self.pico_indicator.display(value)
            self.led.configure(text='● LED ' + value,
                           foreground=self.theme['accent'] if value == 'on' else self.theme['muted'])
        elif key == 'board':
            ms, pending, gpio = value.split()
            self.instruments.time = int(ms)
            pins = ['GP%d' % i for i in range(32) if int(gpio) & (1 << i)]
            self.clock.set('%s ms   ·   %s events\nOutputs high: %s' %
                           (ms, pending, ', '.join(pins) or 'none'))

    def pixels(self, data):
        self.panel_view.update(data)
        if hasattr(self, 'canvas_view') and self.canvas_view.panel:
            self.canvas_view.draw()
        self.oled.delete('all')
        if not data:
            self.oled.create_text(128, 64, text='No frame received', fill=self.theme['display_text'])
            return
        self.frame = self.panel_view.image.zoom(2)
        self.oled.create_image(0, 0, anchor='nw', image=self.frame)

    def can_inject(self):
        return self.ready and self.paused and not self.job.port and not self.job.session.plan.desktop

    def controls(self):
        idle = self.job is None
        self.project_settings.configure(state='normal' if idle and self.session and self.session.project
                                        else 'disabled')
        for index, box in enumerate(self.selectors):
            enabled = idle and self.session and bool(self.session.plan or self.session.project)
            box.configure(state='readonly' if enabled else 'disabled')
        self.stdin.configure(state='normal' if idle else 'disabled')
        ended = self.ready and self.halted_debug
        for name, label in [('Debug', 'Restart'), ('Stop', 'Edit')]:
            caption = label if ended else name
            button = self.buttons[name]
            if button.cget('text') != caption:
                button.configure(text=caption, width=len(caption)+2)
        for name, button in self.buttons.items():
            enabled = idle and bool(self.session and self.session.plan)
            if name in ('Open', 'New'):
                enabled = idle
            elif name == 'Save':
                enabled = idle and bool(self.editors)
            if name == 'Debug':
                enabled = ended or enabled
            if name == 'Run' and ended:
                enabled = self.can_rerun()
            if name in ('Continue', 'Next', 'Step'):
                enabled = self.ready and not ended
            elif name == 'Stop':
                enabled = not idle
            button.configure(state='normal' if enabled else 'disabled')
        self.pace.configure(state='normal' if idle else 'disabled')
        can_install = idle and self.session and self.session.plan and self.session.plan.usb
        self.install_button.configure(state='normal' if can_install else 'disabled')
        self.manage_button.configure(state='normal' if idle else 'disabled')
        if self.job and self.job.port:
            if self.ready or self.live:
                state = 'Finished' if ended else ('Paused' if self.ready and self.paused else 'Running')
                self.clock.set(state + ' · RAM only')
        self.menu_states(idle)
        self.list_points()
        self.inspector.points.refresh_actions()
        for widget in (self.spin, self.apply):
            widget.configure(state='normal' if self.can_inject() and
                             {'tmp102', 'emc2101'}.intersection(self.session.plan.devices) else 'disabled')
        self.entry.configure(state='normal' if self.ready or self.live else 'disabled')
        for widget in (self.event,):
            widget.configure(state='normal' if self.can_inject() else 'disabled')

    def menu_states(self, idle):
        for title, menu in self.menus.items():
            self.refresh_menu(title, menu)
        for name, menu in self.build_choices.items():
            enabled = idle and self.session and self.session.plan
            for index in range(menu.index('end') + 1):
                menu.entryconfigure(index, state='normal' if enabled else 'disabled')

    def confirm(self, exclude=None):
        if self.job:
            self.status.set('Stop the active session first')
            return False
        if not any(e.buf.dirty for e in self.editors if e.buf is not exclude):
            return True
        choice = messagebox.askyesnocancel('CVM Studio', 'Save changes before continuing?')
        return choice is False or (choice is True and
            (self.save() if exclude is None else all(self.save_file(e.buf) for e in self.editors
                                                     if e.buf is not exclude and e.buf.dirty)))

    def choose_project_folder(self, parent, suggested):
        folder = workspace.project_directory(self.prefs['project_directory'])
        try:
            folder.mkdir(parents=True, exist_ok=True)
        except OSError as error:
            messagebox.showerror('Project folder', str(error), parent=parent)
            return None
        return filedialog.asksaveasfilename(parent=parent, initialdir=folder,
                                            initialfile=suggested,
                                            title='Choose a new project directory')

    def new(self, kind=None):
        if self.job:
            return
        name = self.choose_project_folder(self.root, 'hello')
        if name and self.confirm():
            try:
                target = {'desktop': 'vm', 'hello': 'sim-pico2'}.get(kind)
                self.load(new_project(Path(name), target), confirmed=True)
            except (ValueError, OSError, TypeError, RecursionError) as error:
                messagebox.showerror('Cannot create project', str(error))

    def point_buffers(self):
        if not self.session:
            return []
        return self.session.buffers if self.session.project else self.session.documents

    def list_points(self):
        if self.job:
            return
        self.inspector.points.clear()
        for buf in self.point_buffers():
            for row in sorted(buf.points):
                state = 'Disabled' if row in buf.disabled_points else 'Requested'
                self.inspector.points.add(buf.path, row, f'{self.session.title(buf)}:{row}', state)

    def remove_point(self, path, row, identifier=None):
        """Remove the saved request even if the VM could not bind it."""
        if self.job and not self.ready:
            return
        for buf in self.point_buffers():
            if buf.path == path:
                buf.points.discard(row)
                buf.disabled_points.discard(row)
        for editor in self.editors:
            if editor.buf.path == path:
                editor.hide_hint()
                editor.inactive.pop(row, None)
                editor.states.pop(row, None)
                editor.anchor_points()
                editor.lines()
        if identifier:
            self.send('delete ' + identifier)
        elif not self.job:
            self.list_points()
        else:
            self.inspector.points.discard(path, row)

    def remember_clear(self):
        saved = [(buf, workspace.fingerprint(buf), buf.points.copy(), buf.disabled_points.copy())
                 for buf in self.point_buffers() if buf.points]
        live = []
        if self.job:
            for _, pc, condition in self.hit_totals:
                suffix = ' if ' + condition[3:] if condition else ''
                live.append((pc, suffix, self.active_points[pc]))
        if saved or live:
            self.cleared_points = self.session, self.job, saved, live

    def can_undo_clear(self):
        if not self.cleared_points or (self.job and not self.ready):
            return False
        session, job, saved, _ = self.cleared_points
        if session is not self.session or job is not self.job or (job and self.active_points):
            return False
        buffers = self.point_buffers()
        return not any(b.points for b in buffers) and all(
            b in buffers and workspace.fingerprint(b) == digest for b, digest, _, _ in saved)

    def undo_clear(self):
        if not self.can_undo_clear():
            return
        _, _, saved, live = self.cleared_points
        self.cleared_points = None
        for buf, _, points, disabled in saved:
            buf.points.update(points)
            buf.disabled_points.update(disabled)
        for editor in self.editors:
            editor.anchor_points()
            editor.lines()
        if not self.job:
            self.list_points()
        elif live:
            for pc, suffix, state in live:
                self.pending.append('break ' + pc + suffix)
                if state == 'disabled':
                    self.disable_on_bind.add(pc)
            self.send(self.pending.pop(0))
        else:
            self.sync_points()
        self.inspector.points.refresh_actions()

    def breakpoints(self, clear=False):
        if (self.job and not self.ready) or (not clear and not self.editors):
            return
        if clear:
            self.remember_clear()
            for buf in self.point_buffers():
                buf.points.clear()
                buf.disabled_points.clear()
            self.list_points()
            for editor in self.editors:
                editor.points.clear()
                editor.reset_points()
                editor.anchor_points()
                editor.lines()
            if self.job:
                panel = self.inspector.points
                self.pending.extend('delete ' + record[2] for record in panel.rows.values() if record[2])
                panel.clear()
                if self.pending:
                    self.send(self.pending.pop(0))
            self.inspector.points.refresh_actions()
        else:
            self.editors[self.tabs.index('current')].toggle(None)

    def edit(self, action):
        if self.editors and (not self.job or action in ('Copy', 'SelectAll')):
            t = self.editors[self.tabs.index('current')].text
            if action == 'Delete':
                if t.tag_ranges('sel'):
                    t.delete('sel.first', 'sel.last')
                else:
                    t.delete('insert')
            else:
                t.event_generate('<<%s>>' % action)

    def find_match(self, direction):
        if self.editors:
            if not self.findbar.winfo_manager():
                self.findbar.show()
            self.findbar.count(direction=direction)

    def replace_dialog(self, event=None, entire=False):
        if self.editors and not self.job:
            dialog = editing.Search(self)
            if entire:
                dialog.scope.set(True)
        return 'break'

    def bookmark(self,toggle):
        if not self.editors:
            return
        e = self.editors[self.tabs.index('current')]
        line = int(e.text.index('insert').split('.')[0])
        if toggle:
            e.bookmarks.symmetric_difference_update({line})
            e.lines()
        elif e.bookmarks:
            dest = min(e.bookmarks,key=lambda n:(n<=line,n))
            e.text.mark_set('insert','%d.0'%dest)
            e.text.see('insert')

    def position(self):
        if self.editors and self.tabs.select():
            e = self.editors[self.tabs.index('current')]
            t = e.text
            row, col = t.index('insert').split('.')
            selection = t.tag_ranges('sel')
            size = len(t.get(*selection)) if selection else 0
            self.location.set('Ln %s  Col %d  Selected %d  UTF-8  %s' %
                              (row, int(col)+1, size, 'LF' if e.buf.eol == '\n' else 'CRLF'))

    def find(self, event=None):
        if self.editors:
            self.findbar.show()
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

    def change_project(self, action):
        """Wait for the debugger worker to release the old project before switching."""
        if not self.job:
            action()
        elif self.completed_debug and self.ready and not self.closing:
            self.after_debug = action
            self.stop()
        else:
            self.status.set('Stop the active session first')

    def open_project(self):
        self.change_project(self.choose_project)

    def choose_project(self):
        folder = workspace.project_directory(self.prefs['project_directory'])
        name = filedialog.askopenfilename(initialdir=folder if folder.is_dir() else Path.home(),
                                          filetypes=[('CVM project', '*.json')])
        if name:
            self.load(Path(name))

    def example(self, name):
        if self.job:
            self.status.set('Stop the session to change projects')
            return
        if not self.confirm():
            return
        folder = workspace.project_directory(self.prefs['project_directory'])/name
        path = folder/'project.json'
        try:
            workspace.check_example_location(path)
            self.load(path if path.exists() else create(name, folder), confirmed=True)
        except (OSError, RuntimeError, ValueError, TypeError, KeyError) as error:
            messagebox.showerror('Example', str(error))

    def load(self, path, confirmed=False):
        if not confirmed and not self.confirm():
            return
        try:
            session = Session(path)
        except (OSError, ValueError, TypeError, RecursionError) as error:
            messagebox.showerror('Cannot open project', str(error))
            return
        editing.discard(self)
        workspace.remember(self)
        palette = self.base_theme
        local = session.local.parent/'theme.json'
        if not self.fixed_theme and local.is_file():
            try:
                palette = load_theme(local, self.base_theme)
            except (ValueError, RecursionError, OSError) as error:
                messagebox.showwarning('Ignoring local theme', str(error))
        self.last_source = None
        self.apply_palette(palette)
        self.cleared_points = None
        self.session = session
        self.panes.mode = None
        workspace.restore_members(session)
        self.stdin.delete('1.0', 'end')
        self.arguments.delete(0, "end")
        self.allow_files.set(False)
        self.live_mode.set(session.language == 'basic')
        self.paths = [session.path] + [p for p in self.paths if p != session.path][:9]
        self.recent_menu()
        self.project.set(session.path.parent.name)
        self.refresh_files()
        self.settings()
        self.root.update_idletasks()
        workspace.restore(self)
        self.list_points()
        editing.recover(self)
        self.status.set(str(session.path))

    def apply_palette(self, palette):
        if palette != self.theme:
            if self.code.timer:
                self.root.after_cancel(self.code.timer)
            # Rebuild only between projects, after the unsaved edits check.
            for editor in self.editors:
                if editor.pending:
                    editor.text.after_cancel(editor.pending)
            self.editors.clear()
            self.root.configure(menu='')
            for child in self.root.winfo_children():
                child.destroy()
            self.theme = palette
            self.mono.configure(size=self.prefs['size'] or palette['font_size'])
            self.widgets()
            self.recent_menu()

    def recent_menu(self):
        self.welcome.refresh()
        self.recent_projects.delete(0, 'end')
        self.recent.delete(0, 'end')
        for submenu in self.recent.winfo_children():
            submenu.destroy()
        forget = tk.Menu(self.recent, tearoff=False)
        for item in self.file_paths:
            label = str(item) + ('' if item.is_file() else ' (missing)')
            self.recent.add_command(label=label, command=lambda p=item: self.open_recent(p, True))
            forget.add_command(label=str(item), command=lambda p=item: self.forget_recent(p, True))
        if self.paths and self.file_paths:
            self.recent.add_separator()
            forget.add_separator()
        for item in self.paths:
            label = str(item) + ('' if item.is_file() else ' (missing)')
            self.recent_projects.add_command(label=label, command=lambda p=item: self.change_project(lambda: self.open_recent(p)))
            self.recent.add_command(label=label, command=lambda p=item: self.change_project(lambda: self.open_recent(p)))
            forget.add_command(label=str(item), command=lambda p=item: self.forget_recent(p))
        if self.paths or self.file_paths:
            self.recent.add_separator()
            self.recent.add_cascade(label='Remove from list', menu=forget)

    def forget_recent(self, path, document=False):
        (self.file_paths if document else self.paths).remove(path)
        self.recent_menu()
        workspace.remember(self)

    def open_recent(self, path, document=False):
        if path.is_file():
            if document:
                self.open_file(path)
            else:
                self.load(path)
        elif messagebox.askyesno('Missing path', 'Remove missing path from list?\n' + str(path)):
            self.forget_recent(path, document)

    def settings(self):
        self.explorer.inventory()
        plan = self.session.plan
        self.board.set(target_name(plan.options[1], plan.usb))
        self.mode.set(plan.build_type)
        self.target_panel(plan)
        self.reset()
        self.controls()

    def device_snapshot(self, info, directory):
        """Cache reported metadata without keeping the serial device open."""
        version = info.split()[1] if info.startswith('CVM ') and len(info.split()) > 1 else '?'
        apps = ['  ' + row.replace(' autorun', ' B · startup') +
                ('' if row.endswith(' autorun') else ' B') for row in directory]
        cpu = studio_monitor.processor(info) or 'Unknown processor'
        self.board_summary.set(cpu + ' · Monitor ' + version + '\nInstalled (last check)\n' +
                               ('\n'.join(apps) if apps else '  No applications'))

    def show_advanced(self):
        """Change visibility only. Recording and virtual time continue unchanged."""
        self.clock_label.pack_forget()
        self.instruments.bar.pack_forget()
        if self.advanced.get():
            self.clock_label.pack(anchor='w')
            self.instruments.bar.pack(fill='x', pady=3)

    def target_panel(self, plan, port=None):
        self.canvas_button.pack_forget()
        self.oled_tools.pack_forget()
        if plan.usb or port or 'ssd1306' not in plan.devices:
            self.panel_view.close()
        self.host.pack_forget()
        self.clock_label.pack_forget()
        self.advanced_toggle.pack_forget()
        self.pace.pack_forget()
        self.sim.pack_forget()
        self.hardware.pack_forget()
        self.pico_indicator.pack_forget()
        if plan.usb or port:
            self.clock_label.pack(before=self.devices, anchor='w')
            self.hardware.pack(fill='x')
            self.board_heading.configure(text='PHYSICAL PICO 2')
            self.led.place_forget()
            self.devices.configure(text=port or self.usb_port or 'Run or Debug to choose a USB port')
            self.clock.set('Connecting · RAM only' if port else 'Run and Debug use RAM')
            for widget in (self.instruments.bar, self.oled, self.temp_row, self.event):
                widget.pack_forget()
            self.sim.pack(fill='x')
            return
        self.board_heading.configure(text='SIMULATOR')
        if not plan.desktop and plan.options[1] == 'sim-pico2':
            self.pico_indicator.pack(before=self.devices, pady=3)
        if not plan.desktop and CAPABILITIES.get('realtime_sim'):
            self.pace.pack(after=self.devices, anchor='w', pady=3)
        self.led.place(relx=1.0, y=0, anchor='ne')
        if 'tmp102' in plan.devices:
            self.spin.configure(from_=-40, to=125, increment=0.0625, format='%.4f')
        else:
            self.spin.configure(from_=-64, to=127, increment=1, format='%.0f')
        self.instruments.bar.pack_forget()
        self.oled.pack_forget()
        self.temp_row.pack_forget()
        self.event.pack_forget()
        if 'ssd1306' in plan.devices:
            self.panel_view.address = '0x3D' if '--ssd1306=0x3d' in plan.options else '0x3C'
            self.oled.pack(pady=6)
            self.oled_tools.pack()
        if {'tmp102', 'emc2101'}.intersection(plan.devices):
            self.sensor.configure(text=('TMP102' if 'tmp102' in plan.devices else 'EMC2101') + ' °C')
            self.temp_row.pack(fill='x', pady=5)
        if self.session.project and not plan.desktop and 'CVM_EVENT_POLL' in self.session.data.get('requires', []):
            self.event.pack(fill='x', pady=4)
        if not plan.desktop:
            self.advanced_toggle.pack(anchor='w', pady=3)
            self.show_advanced()
        self.devices.configure(text=('Simulated: ' + ', '.join(plan.devices)
                                     if plan.devices else 'Board only'), wraplength=248)
        panel = self.host if plan.desktop else self.sim
        panel.pack(fill='x')
        self.target_body.master.yview_moveto(0)

    def preferences(self):
        if self.session and self.session.project and not self.job:
            Settings(self)
        else:
            self.status.set('Open a project and stop execution to edit its settings')

    def configure(self, event=None):
        if self.job or not self.session or not self.session.plan:
            return
        if not self.session.project:
            settings = self.editors[self.tabs.index('current')].buf.execution
            settings.mode = self.mode.get()
            settings.board = WORKSPACE_TARGETS[self.board.get()]
            settings.usb = self.board.get() == USB_TARGET
            self.code.invalidate()
            self.allow_files.set(False)
            self.select_source()
            return
        try:
            self.session.configure(self.mode.get(), WORKSPACE_TARGETS[self.board.get()],
                                   self.board.get() == USB_TARGET)
            self.status.set('Project settings saved')
        except (OSError, ValueError, TypeError) as error:
            messagebox.showerror('Cannot change project settings', str(error))
        self.settings()

    def refresh_files(self):
        self.interactive.restore()
        self.code.schedule()
        kept = {e.buf: e for e in self.editors}
        for editor in self.editors:
            self.tabs.forget(editor.frame)
            if editor.buf not in self.session.documents:
                if editor.pending:
                    editor.text.after_cancel(editor.pending)
                editor.frame.destroy()
        if str(self.no_tabs) in self.tabs.tabs():
            self.tabs.forget(self.no_tabs)
        if not self.job:
            self.panes.enter('edit')
        if self.session.documents or self.session.project:
            self.welcome.pack_forget()
            self.workbench.pack(fill='both', expand=True)
        else:
            self.panes.mode = None
            self.workbench.pack_forget()
            self.welcome.refresh()
            self.panel_view.close()
            self.welcome.pack(fill='both', expand=True)
        self.editors = []
        self.files.delete(0, 'end')
        self.tabs.configure(style='Documents.TNotebook' if self.session.documents else 'TNotebook')
        self.rows = list(self.session.buffers)
        self.rows.extend(b for b in self.session.documents if b not in self.rows)
        self.titles = self.document_titles()
        for buf in self.rows:
            prefix = '↗ ' if self.session.project and buf not in self.session.buffers else ''
            self.files.insert('end', prefix + self.titles[buf])
        self.explorer.refresh()
        for buf in self.session.documents:
            title = self.titles[buf]
            editor = kept.get(buf)
            if editor:
                self.tabs.add(editor.frame, text=title)
            else:
                editor = Editor(self, buf)
                if self.job:
                    editor.text.configure(state='disabled')
            self.editors.append(editor)
        self.labels()
        if self.editors:
            self.tabs.select(self.session.active)
            self.tab_changed(None)
        else:
            self.findbar.pack_forget()
            self.reset()
            if self.session.project:
                self.tabs.add(self.no_tabs, text='Project')
            self.root.title('CVM Studio — ' + self.project.get())
            self.location.set('')
            self.status_path = None
            self.status.set('Choose a project member' if self.session.project else 'Create or open a file')

    def show_document(self, buf):
        self.session.show(buf)
        if not any(e.buf is buf for e in self.editors):
            self.refresh_files()
        self.tabs.select(self.session.active)
        self.editors[self.session.active].text.focus_set()
        self.controls()

    def manage(self, action):
        if action == 'create':
            return self.request_file()
        if not self.session or not self.session.project or self.job:
            return
        if action in ('rename', 'remove', 'current') and not self.editors:
            return
        path = self.editors[self.tabs.index('current')].buf.path if self.editors else None
        folder = self.session.path.parent
        destination = None
        if action == 'current':
            buf = self.editors[self.tabs.index('current')].buf
            if buf.untitled and not self.save_as(buf):
                return
            path = buf.path
            action = 'add'
        elif action == 'add':
            names = filedialog.askopenfilenames(initialdir=folder, title='Add project files',
                                                  filetypes=[('Sources and headers', SOURCE_FILTER)])
            if not names:
                return
            try:
                for name in names:
                    self.session.change_file('add', Path(name))
                self.status.set('Added %d project files' % len(names))
            except (OSError, ValueError, TypeError) as error:
                messagebox.showerror('Project files', '%s: %s' % (name, error))
            self.refresh_files()
            self.reset()
            return
        elif action == 'remove':
            if not messagebox.askyesno('Remove from project', 'Keep %s on disk and remove it '
                                       'from this project?' % path.name):
                return
        else:
            name = filedialog.asksaveasfilename(initialdir=folder, title=action.title() + ' project file',
                          filetypes=[('Sources and headers', SOURCE_FILTER)])
            if not name:
                return
            if action == 'rename':
                destination = Path(name)
            else:
                path = Path(name)
        try:
            self.session.change_file(action, path, destination)
            self.refresh_files()
            self.reset()
            self.status.set('Project files saved')
        except (OSError, ValueError, TypeError) as error:
            messagebox.showerror('Project files', str(error))

    def cycle(self, direction):
        if self.editors:
            index = (self.tabs.index('current') + direction) % len(self.editors)
            self.tabs.select(index)
            self.editors[index].text.focus_set()
        return 'break'

    def switch_file(self, event):
        if self.files.curselection():
            index = self.files.curselection()[0]
            self.show_document(self.rows[index])

    def tab_changed(self, event):
        if self.editors and self.tabs.select():
            self.files.selection_clear(0, 'end')
            index = self.tabs.index('current')
            self.session.active = index
            self.select_source()
            row = self.rows.index(self.editors[index].buf)
            self.files.selection_set(row)
            self.files.see(row)
            self.explorer.select(self.editors[index].buf)
            buf = self.editors[index].buf
            if not self.job and getattr(self, 'status_path', None) != buf.path:
                self.status.set('Unsaved document · ' + buf.path.name if buf.untitled else str(buf.path))
            self.status_path = buf.path
            self.update_title()
            self.position()
            self.findbar.count()

    def labels(self):
        self.explorer.labels()
        self.position()
        self.update_title()
        for editor in self.editors:
            title = self.titles[editor.buf]
            self.tabs.tab(editor.frame, text=title + (' *' if editor.buf.dirty else ''))

    def save(self):
        if self.job or not self.session:
            return False
        try:
            for buf in self.session.documents:
                if not buf.untitled:
                    buf.check()
        except (OSError, ValueError) as error:
            messagebox.showerror('Cannot save files', str(error))
            return False
        for buf in list(self.session.documents):
            if buf.dirty and not self.save_file(buf):
                return False
        self.status.set('Saved all files')
        return True

    def log(self, name, text, clear=False, detail=False):
        view = self.views[name]
        if name == 'Stderr' and text:
            self.logs.add(view)
        view.configure(state='normal')
        if clear:
            view.delete('1.0', 'end')
        view.insert('end', text, ('vm',) if detail else ())
        if view.compare('end-1c', '>', '1.0+131072c'):
            view.delete('1.0', 'end-131073c')
        if int(view.index('end').split('.')[0]) > 2000:
            view.delete('1.0', 'end-1800lines')
        view.see('end')
        view.configure(state='disabled')

    def diagnostic_name(self, path):
        if self.session and self.session.project:
            try:
                return str(path.relative_to(self.session.path.parent))
            except ValueError:
                return str(path)
        return path.name

    def display_issues(self, issues, origin='Build'):
        self.problem_tree.delete(*self.problem_tree.get_children())
        self.diagnostics = {}
        self.problem_tree.heading('message', text=origin + ' diagnostic')
        for i, issue in enumerate(issues):
            self.diagnostics[str(i)] = f'{issue.path}:{issue.row}:{issue.col}: {issue.message}'
            self.problem_tree.insert('', 'end', str(i), text=self.diagnostic_name(issue.path),
                                 values=('%d:%d' % (issue.row, issue.col), issue.message))

        if self.diagnostics:
            self.select_problem(0)
        self.describe_problem()

    def select_problem(self, index):
        item = str(index)
        if self.problem_tree.exists(item):
            self.problem_tree.selection_set(item)
            self.problem_tree.focus(item)
            self.problem_tree.see(item)

    def describe_problem(self, event=None):
        selection = self.problem_tree.selection()
        text = self.diagnostics.get(selection[0], '') if selection else ''
        self.problem_text.configure(state='normal')
        self.problem_text.delete('1.0', 'end')
        self.problem_text.insert('1.0', text)
        self.problem_text.yview_moveto(0)
        self.problem_text.configure(state='disabled')
        self.copy_issue.state(['!disabled' if text else 'disabled'])

    def copy_problem(self):
        self.root.clipboard_clear()
        self.root.clipboard_append(self.problem_text.get('1.0', 'end-1c'))

    def reset(self):
        self.canvas_button.pack_forget()
        self.canvas_view.close()
        self.canvas_view.update(b'')
        self.display_issues([])
        self.inspector.clear()
        self.instruments.reset()
        self.clear_marks()
        for name in self.views:
            self.log(name, '', True)
        self.output_mode()
        self.values.delete(0, 'end')
        if self.session and self.session.plan and self.session.plan.usb:
            self.clock.set('Run and Debug use RAM')
        else:
            self.clock.set('Waiting for a session')
        self.pico_indicator.display(None)
        self.led.configure(text='●', foreground=self.theme['muted'])
        self.temp.set('23')
        self.pixels(b'')

    def clear_marks(self):
        for editor in self.editors:
            for tag in ('current', 'error'):
                editor.text.tag_remove(tag, '1.0', 'end')

    def locate(self, path, line, col=1, tag='current'):
        if tag != 'cursorline':
            self.clear_marks()
        for buf in self.session.buffers:
            if buf.path == path and buf not in self.session.documents:
                self.show_document(buf)
                if self.job:
                    self.editors[self.session.active].text.configure(state='disabled')
                break
        for editor in self.editors:
            if path == editor.buf.path and line:
                self.tabs.select(editor.frame)
                offset = col - 1
                if tag == 'error' and offset:
                    # Preprocessor columns count bytes. Tk indexes characters.
                    text = editor.text.get('%d.0' % line, '%d.end' % line)
                    offset = len(text.encode('utf-8')[:offset].decode('utf-8', 'ignore'))
                pos = '%d.%d' % (line, offset)
                editor.text.tag_add(tag, '%d.0' % line, '%d.end+1c' % line)
                editor.text.mark_set('insert', pos)
                editor.text.see(pos)
                break

    def next_error(self, event=None, direction=1):
        if self.session and not self.job and self.session.issues:
            if direction < 0 and self.session.issue == -1:
                self.session.issue = 0
            self.session.issue = (self.session.issue + direction) % len(self.session.issues)
            self.select_problem(self.session.issue)
            issue = self.session.issues[self.session.issue]
            path = issue.path
            if path.is_absolute():
                try:
                    path = path.resolve()
                    # A quoted header can be part of the build without being
                    # listed in the manifest. Stay inside the active project.
                    if (self.session.project and path.suffix == '.h'
                            and self.session.path.parent in path.parents
                            and not any(b.path == path for b in self.rows) and path.is_file()):
                        self.open_file(path)
                except (OSError, RuntimeError):
                    pass
            self.locate(path, issue.row, issue.col, 'error')
            # Reopening a closed file schedules a frontend check. Its result
            # would erase the linker diagnostics even though no edit occurred.
            if self.session.project:
                self.code.invalidate()
            self.status_path = path
            self.status.set(issue.message)

    def tree(self):
        if not self.session or not self.session.project:
            return
        if not self.visible(self.side):
            self.toggle_panel(self.side)
        self.explorer.tree.focus_set()

    def problem(self, event):
        if self.session and self.problem_tree.focus():
            self.session.issue = int(self.problem_tree.focus()) - 1
            self.next_error()

    def confirm_files(self):
        if self.allow_files.get() and not messagebox.askyesno(
                'Allow host file access?',
                'This program can read, change and delete files anywhere your account can. '
                'Only allow trusted code. Relative paths start in the project or source folder.',
                default='no', parent=self.root):
            self.allow_files.set(False)

    def request_debug(self):
        """Offer the same build selector change for the menu, toolbar and shortcut."""
        if self.job or not self.session or not self.session.plan or self.session.plan.debuggable:
            return self.start('debug')
        dialog = tk.Toplevel(self.root)
        dialog.title('Switch to Debug?')
        dialog.transient(self.root)
        ttk.Label(dialog, padding=16, wraplength=400,
                  text='Release builds omit source information. Switch the current build '
                       'type to Debug to use breakpoints and step through your code. '
                       'You can select Release again in the toolbar.').pack()
        actions = ttk.Frame(dialog, padding=(12, 0, 12, 12))
        actions.pack(anchor='e')

        def switch():
            dialog.destroy()
            self.mode.set('Debug')
            self.configure()
            if self.session and self.session.plan and self.session.plan.debuggable:
                self.start('debug')

        cancel = ttk.Button(actions, text='Cancel', command=dialog.destroy)
        cancel.pack(side='left', padx=6)
        ttk.Button(actions, text='Switch to Debug and start', command=switch).pack(side='left')
        dialog.bind('<Escape>', lambda event: dialog.destroy())
        dialog.grab_set()
        cancel.focus_set()

    def can_rerun(self):
        # Do not change targets after a one-off USB debug command.
        return (self.ready and self.halted_debug and self.job is not None
                and bool(self.job.port) == bool(self.job.session.plan.usb))

    def rerun(self):
        context = self.job.session

        def run_again():
            if not context.project:
                self.show_document(context.buffers[0])
            self.start('run')

        self.after_debug = run_again
        self.stop()

    def start(self, action, current=False, usb=False):
        if self.ready and self.halted_debug and not current and not usb:
            if action == 'debug':
                return self.send('restart')
            if action == 'run' and self.can_rerun():
                return self.rerun()
        if self.job or not self.session:
            return
        context = self.session
        export = None
        if action == 'export':
            if not context.project or not context.plan.desktop:
                return
            suffix = '.exe' if sys.platform == 'win32' else ''
            name = filedialog.asksaveasfilename(
                parent=self.root, title='Build standalone executable · Release',
                initialdir=context.path.parent, initialfile=Path(context.plan.output).name + suffix,
                defaultextension=suffix)
            if not name:
                return
            try:
                export = Export(context, name)
            except (OSError, ValueError) as error:
                messagebox.showerror('Cannot export executable', str(error), parent=self.root)
                return
        if current or not context.project:
            if not self.editors:
                return
            context = self.single_file(self.editors[self.tabs.index('current')].buf)
            if not context:
                return
        if action != 'clean' and not self.save_includes(context):
            return
        if action == 'debug' and not context.plan.debuggable:
            self.status.set('Select Debug before starting the debugger')
            return
        port = None
        if action in ('run', 'debug') and (usb or context.plan.usb):
            if context.plan.options[1] != 'sim-pico2':
                self.status.set('Choose Build → Target → Pico 2 (Hardware) for USB debugging.')
                return
            port = studio_monitor.execution_port(self, action)
            if not port:
                return
        self.code.invalidate()
        self.reset()
        self.interactive.restore()
        self.panes.enter(action if action in ('run', 'debug') else 'build')
        self.logs.select(self.views['Build'])
        self.build_name = context.plan.sources[0].name
        self.status.set('Preparing ' + self.build_name + '…')
        self.cleared_points = None
        self.pending = []
        self.disable_on_bind = set()
        for editor in self.editors:
            editor.text.configure(state='disabled')
        self.step_focus = False
        self.exit_status = None
        self.inspector.stop_site = self.inspector.break_id = self.inspector.last_stop = None
        self.first_debug_stop = action == 'debug'
        self.active_points = {}
        self.hit_totals = {}
        self.hit_offsets = {}
        data = self.stdin.get('1.0', 'end-1c').encode() if context.plan.desktop else b''
        if action == 'debug' and not context.plan.desktop and not port:
            self.instruments.begin(context.path)
        self.job = Job(context, action, self.messages, data)
        self.job.port = port
        self.job.export = export
        self.job.realtime = bool(action == 'run' and not port and not context.plan.desktop
                                 and CAPABILITIES.get('realtime_sim') and self.realtime.get())
        if port:
            self.target_panel(context.plan, port)
        if context.plan.desktop:
            self.job.files = self.allow_files.get() and not (current and self.session.project)
            self.job.interactive = self.live_mode.get() and not data
            self.job.arguments = self.arguments.get()
        self.controls()
        # Collect cycles from closed dialogs on Tk's owner thread.
        gc.collect()
        threading.Thread(target=self.job.work, daemon=True).start()

    def stop(self):
        if self.job:
            self.ready = False
            self.controls()
            self.status.set('Stopping…')
            self.job.stop()

    def temperature(self):
        if 'tmp102' in self.session.plan.devices:
            try:
                counts = float(self.temp.get()) * 16
                if counts.is_integer() and -640 <= counts <= 2000:
                    self.send('control 0x48 temperature16 %d' % int(counts))
                    return
            except ValueError:
                pass
            self.status.set('Enter -40 to 125 °C in 0.0625 °C steps')
            return
        try:
            value = int(self.temp.get())
            if -64 <= value <= 127:
                self.send('control 0x4c temperature %d' % value)
                return
        except ValueError:
            pass
        self.status.set('Enter a temperature from -64 to 127 °C')

    def console_action(self, action):
        view = self.views['Stderr' if self.logs.select() == str(self.views['Stderr']) else 'Console']
        data = view.get('1.0', 'end-1c')
        try:
            if action == 'load' and not self.job:
                name = filedialog.askopenfilename()
                if name:
                    text = Path(name).read_text(encoding='utf-8')
                    self.stdin.delete('1.0', 'end')
                    self.stdin.insert('1.0', text)
            elif action == 'eof' and self.live:
                self.job.lines.put_nowait(None)
                self.live = False
                self.controls()
            elif action == 'clear':
                self.log('Stderr' if view is self.views['Stderr'] else 'Console', '', True)
            elif action == 'copy':
                self.root.clipboard_clear()
                self.root.clipboard_append(data)
            elif action == 'save':
                name = filedialog.asksaveasfilename()
                if name:
                    Path(name).write_text(data, encoding='utf-8')
        except (OSError, ValueError, queue.Full) as error:
            self.status.set('Console I/O failed ' + str(error))

    def command(self, event):
        if self.live:
            try:
                line = (self.entry.get() + '\n').encode()
                if self.job.action == 'debug' and len(line) > 256:
                    self.status.set('Enter at most 255 bytes of program input')
                    return
                self.job.lines.put_nowait(line)
                if self.job.action == 'debug':
                    self.live = False
                    self.status.set('Running')
                self.entry.delete(0, 'end')
                self.controls()
            except queue.Full:
                self.status.set('Input busy. Try again.')
            return
        command = self.entry.get().strip()
        self.entry.delete(0, 'end')
        if command:
            self.send(command)

    def send(self, command):
        if not self.ready:
            return
        verb = (command.split() or [''])[0]
        if self.halted_debug and verb in ('c', 'continue', 'next', 'n', 's', 'step', 'si', 'finish', 'until'):
            self.status.set('Program finished · Restart to debug again or Edit to change the source')
            return
        if verb in ('control', 'temperature', 'gpio', 'event', 'advance') and not self.can_inject():
            self.status.set('Restart and pause before changing simulator inputs')
            return
        if len(command.encode()) > 253 or '\n' in command or '\r' in command:
            self.status.set('Command must be one line, at most 253 bytes')
            return
        if verb in ('restart', 'run', 'c', 'continue', 'next', 'n', 's', 'step', 'si', 'finish', 'until'):
            self.inspector.last_stop = None
            self.inspector.entry_hint.pack_forget()
        self.step_focus = command in ('step', 'next', 'finish', 'si') and self.root.focus_get() != self.entry
        self.entry.delete(0, 'end')
        self.ready = False
        self.controls()
        self.log('Debugger', '> ' + command + '\n', detail=True)
        self.status.set('Debugger   /   ' + command)
        try:
            self.job.child.stdin.write((command + '\n').encode())
            self.job.child.stdin.flush()
            # Dispatch succeeded. Clear the previous pass before polling for output.
            if verb in ('restart', 'run'):
                # cvmdbg retains cumulative counts across guest restarts.
                self.hit_offsets = self.hit_totals.copy()
                self.exit_status = None
                for pane in ('Console', 'Stderr'):
                    self.log(pane, '', True)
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
                action, self.after_debug = self.after_debug, None
                if action and not self.closing:
                    action()
                if self.closing:
                    self.closing = False
                    self.interactive.restore()
                    if self.confirm() and self.instruments.confirm_exit() and self.interactive.confirm_exit():
                        editing.discard(self)
                        workspace.remember(self)
                        self.root.destroy()
                        return
            elif key == "analysis":
                self.code.receive(*value)
            elif self.job.cancelled.is_set():
                continue
            elif key == 'device':
                self.device_snapshot(*value)
                self.clock.set('Connected · RAM only')
            elif key == 'stage':
                self.status.set(self.build_name + '  ·  ' + value)
            elif key == 'running':
                self.live = value
                if self.job.port:
                    self.clock.set('Running · RAM only')
                prompt = 'Waiting for program input · type below and press Enter' if self.job.action == 'debug' else 'Running · enter input below'
                self.status.set(prompt if value else 'Running')
                self.logs.select(self.views['Console'])
                self.controls()
                if value:
                    self.entry.focus_set()
            elif key == 'stderr':
                self.log('Stderr', value)
            elif key == 'guest':
                self.log('Console', value)
            elif key == 'debug':
                if value.strip() == 'instruction limit reached' and self.inspector.running:
                    self.inspector.expired = True
                else:
                    self.inspector.transcript(value)
            elif key == 'result':
                self.exit_status = int(value)
            elif key == 'point':
                fields = value.split()
                self.active_points[fields[3]] = fields[1]
                # IDs belong to this debugger instance. Wait for the actual
                # binding before disabling a saved source breakpoint.
                if fields[3] in self.disable_on_bind:
                    self.disable_on_bind.remove(fields[3])
                    self.pending.append('disable ' + fields[0].lstrip('#'))
                location = self.pc_locations.get(fields[3], (None, 0))
                path, row = location
                site = '%s:%d' % (path.name, row) if path else 'PC ' + fields[3]
                condition = 'If ' + ' '.join(fields[6:]) if len(fields) > 6 else ''
                identity = (fields[0], fields[3], condition)
                total = int(fields[5])
                self.hit_totals[identity] = total
                if total < self.hit_offsets.get(identity, 0):
                    self.hit_offsets.pop(identity)  # Counter reset or replacement.
                hits = total - self.hit_offsets.get(identity, 0)
                self.inspector.points.add(path, row, site, fields[1], fields[0], str(hits), condition)
            elif key in self.inspector.boxes:
                self.inspector.boxes[key].insert('end', value)
            elif key == 'scenario':
                self.instruments.scenario.append(value)
            elif key == 'applied':
                self.instruments.record(value)
            elif key == 'canvas':
                mask, pages = value.split()
                count = bin(int(mask)).count('1')
                self.canvas_view.dirty = count
                self.canvas_view.mask = int(mask)
                self.canvas_view.panel = None if self.job.port else self.panel_view
                self.canvas_view.address = f'Guest canvas · {count} dirty pages'
                self.canvas_view.update(unpack_pages(bytes.fromhex(pages)))
                self.canvas_button.pack(before=self.devices, anchor='w')
            elif key in ('input', 'board', 'oled', 'oled_idle', 'temperature', 'led', 'gpio_input'):
                self.instrument(key, value)
            elif key == 'at':
                self.canvas_button.pack_forget()
                self.canvas_view.update(b'')
                table = self.instruments.table
                table.delete(*table.get_children())
                self.inspector.points.remember_view()
                self.inspector.clear()
                self.active_points.clear()
                self.hit_totals.clear()
                if self.first_debug_stop:
                    self.pc_locations = {pc: location for location, sites in self.job.sites.items()
                                         for pc in sites.values()}
                pc, row, path = value.split(' ', 2)
                self.pc = pc
                self.locals = []
                self.inspector.stop_site = (Path(path), int(row))
                self.locate(*self.inspector.stop_site)
            elif key == 'local':
                self.locals.append(value)
            elif key == 'ready' and not self.job.cancelled.is_set():
                self.ready = True
                self.paused = value == 'paused'
                self.halted_debug = value == 'halted'
                self.completed_debug = self.halted_debug and self.exit_status == 0
                if value == 'halted':
                    self.clear_marks()
                if self.inspector.running and self.inspector.expired and value == 'paused':
                    self.inspector.resume()
                    continue
                self.inspector.pause()
                # Later stops refresh the data without changing the user's output tab.
                if self.first_debug_stop:
                    if self.paused and self.inspector.stop_site and self.inspector.stop_site[1]:
                        self.inspector.entry_hint.show_once()
                    self.output_mode(debugging=True)
                    self.logs.select(self.views['Debugger'])
                self.labels()
                self.values.delete(0, 'end')
                for local in self.locals:
                    self.values.insert('end', local)
                self.inspector.describe(value)
                self.log('Build', self.job.session.build, True)
                self.controls()
                for removed in self.hit_offsets.keys() - self.hit_totals.keys():
                    del self.hit_offsets[removed]
                self.sync_points()
                self.inspector.points.restore_view()
                if value == 'halted' and self.exit_status is not None:
                    destination = self.output_hint(self.job.session)
                    if not self.exit_status and self.canvas_view.image and self.canvas_view.dirty:
                        destination = 'OLED warning: unsent changes. Call gfx_show() or GFX_SHOW().'
                    self.status.set(f'Program finished · exit code {self.exit_status} · {destination} · Restart or Edit')
                if self.pending:
                    self.send(self.pending.pop(0))
                elif self.root.focus_get() == self.inspector.points.tree and self.inspector.points.winfo_viewable():
                    # Leave keyboard navigation with the user across table refreshes.
                    pass
                elif self.step_focus and self.editors:
                    self.editors[self.tabs.index('current')].text.focus_set()
                else:
                    self.entry.focus_set()
        self.root.after(30, self.poll)

    def sync_points(self):
        rejected = []
        editors = {e.buf: e for e in self.editors}
        for editor in self.editors:
            editor.reset_points()
        for pc, state in self.active_points.items():
            path, line = self.pc_locations.get(pc, (None, 0))
            for editor in self.editors:
                if editor.buf.path == path:
                    editor.states[line] = state
                    editor.lines()
        for buf in self.point_buffers():
            editor = editors.get(buf)
            for row in sorted(buf.points):
                sites = self.job.sites.get((buf.path, row), {})
                pc = next(iter(sites.values())) if len(sites) == 1 else None
                if self.first_debug_stop and pc:
                    self.pending.append('break ' + pc)
                    if row in buf.disabled_points:
                        self.disable_on_bind.add(pc)
                state = self.active_points.get(pc, 'rejected')
                if not self.pending and state != 'rejected':
                    if state == 'disabled':
                        buf.disabled_points.add(row)
                    else:
                        buf.disabled_points.discard(row)
                if state == 'rejected':
                    reason = ('No executable code on this line' if not sites else
                              'Multiple code locations for this line' if len(sites) > 1 else
                              'Breakpoint not installed in this session')
                    rejected.append((buf, row, reason))
                if editor:
                    editor.states[row] = state if not self.pending else 'requested'
            if editor:
                editor.lines()
        self.first_debug_stop = False
        if not self.pending:
            self.disable_on_bind.clear()
            for buf, row, reason in rejected:
                self.inspector.points.add(buf.path, row, f'{self.session.title(buf)}:{row}',
                                          'Inactive', explanation=reason)
                if buf in editors:
                    editors[buf].inactive[row] = reason

    def output_hint(self, session):
        if session.plan and 'ssd1306' in session.plan.devices:
            if not self.views['Console'].get('1.0', 'end-1c').strip():
                return 'Check physical OLED' if self.job and self.job.port else 'See simulated OLED'
        return 'Output in Console'

    def finish(self, status):
        self.canvas_button.pack_forget()
        self.canvas_view.close()
        self.canvas_view.update(b'')
        self.inspector.entry_hint.pack_forget()
        self.completed_debug = self.halted_debug = False
        self.explorer.inventory()
        self.inspector.pause()
        self.live = False
        self.cleared_points = None
        action = self.job.action
        monitor_done = getattr(self.job, "monitor_done", None)
        s = self.job.session
        if self.job.port:
            if self.job.port_failed:
                studio_monitor.forget_port(self)
            self.target_panel(self.session.plan)
            if not self.session.plan.usb:
                self.clock.set('USB disconnected')
        self.job = None
        self.panes.enter('edit')
        self.output_mode()
        if self.panes.choices.get(self.panes.mode + '/output') is not False or status == 'Build failed':
            self.show_output(self.views['Build'])
        self.ready = False
        for editor in self.editors:
            editor.text.configure(state='normal')
            editor.reset_points()
            editor.lines()
        self.labels()
        self.clear_marks()
        self.controls()
        if status.startswith('Guest exit '):
            code = status.split()[-1]
            message = 'Program finished successfully' if code == '0' else 'Program finished'
            if code == '0' and s.console.rstrip().endswith('OLED warning: unsent changes. Call gfx_show() or GFX_SHOW().'):
                message += ' · OLED warning: unsent changes. See Console'
            elif s.plan and 'ssd1306' in s.plan.devices and not s.console and code == '0':
                message += ' · ' + ('Check physical OLED' if s.plan.usb else 'See simulated OLED')
            status = message + ' · exit code ' + code
        self.status.set(status)
        if monitor_done and not self.closing:
            monitor_done(s.artifact if status == "Build passed" else None)
        if self.editors and (action == 'debug' or self.root.focus_get() == self.entry):
            self.editors[self.tabs.index('current')].text.focus_set()
        if s is not self.session:
            editing.discard(self, [e for e in self.editors if e.buf in s.buffers and not e.buf.dirty])
            self.session.issues = s.issues
            self.session.issue = -1
            self.session.build = s.build
            self.session.console = s.console
            if not self.session.project:
                self.session.artifact = s.artifact
                self.select_source()
        self.log('Build', s.build, True)
        self.display_issues(s.issues)
        if status == 'Build failed':
            self.logs.select(self.problems if s.issues else self.views['Build'])
            self.next_error()
        elif action == 'run' and s.resources:
            if status.startswith('Action failed'):
                self.log('Build', status + '\n')
                self.show_output(self.views['Build'])
                return
            self.log('Build', s.runtime)
            self.logs.select(self.views['Build' if s.runtime else 'Console'])
            for key, value in s.snapshot:
                self.instrument(key, value)
        elif action == 'debug' and s.resources:
            if status.startswith('Action failed') or status == 'Debugger exit 125':
                self.log('Debugger', status + '\n')
                self.show_output(self.views['Debugger'])
            else:
                self.logs.select(self.views['Console'])

    def close(self):
        if self.job:
            self.closing = True
            self.stop()
        elif self.confirm() and self.instruments.confirm_exit() and self.interactive.confirm_exit():
            self.interactive.restore()
            editing.discard(self)
            workspace.remember(self)
            self.root.destroy()

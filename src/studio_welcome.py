"""Startup actions and private recent paths, separate from the editor panes."""
from tkinter import ttk

import studio_help
import studio_monitor
from studio_settings import PICO_SIM_TARGET, Wizard, scroll_body, TARGETS, target_name
from studio_workspace import Preferences
from studio_session import defaults, save_json
from cvmproject import SOURCES, VERSION, user_directory
from tkinter import messagebox


class Welcome(ttk.Frame):
    def __init__(self, app, examples):
        super().__init__(app.root)
        self.app = app
        body = scroll_body(self, app.theme['background'], 760, 460)
        header = ttk.Frame(body, padding=(32, 16), style='Welcome.TFrame')
        style = ttk.Style(self)
        style.configure('Welcome.TFrame', background=app.theme['header'])
        header.pack(fill='x')
        ttk.Label(header, text='CVM  /  STUDIO', font=('TkDefaultFont', 13, 'bold'),
                  foreground=app.theme['header_accent'], background=app.theme['header']).pack(anchor='w')
        ttk.Label(header, text=VERSION + '   ·   SDK files checked', foreground=app.theme['header_accent'],
                  background=app.theme['header']).pack(anchor='w')
        columns = ttk.Frame(body, padding=(32, 18))
        columns.pack(fill='both', expand=True)
        start = ttk.Frame(columns)
        start.pack(side='left', anchor='n', fill='y')
        ttk.Label(start, text='Start coding', font=('TkDefaultFont', 18, 'bold')).pack(anchor='w')
        ttk.Label(start, text='Start with a file or choose a project.', wraplength=330,
                  foreground=app.theme['muted']).pack(anchor='w', pady=(6, 16))
        for title, fn in [('New file', app.new_file), ('Open file…', app.open),
                          ('New project…', lambda: Wizard(app)), ('Open project…', app.open_project)]:
            button = ttk.Button(start, text=title, command=fn,
                                style='Run.TButton' if title == 'New file' else 'TButton')
            button.pack(fill='x', pady=2)
        if '.bas' in SOURCES:
            ttk.Button(start, text='New BASIC file', command=lambda: app.new_file('.bas')).pack(fill='x', pady=2)
        ttk.Button(start, text='Interactive', command=app.interactive.open).pack(fill='x', pady=2)
        ttk.Separator(start).pack(fill='x', pady=8)
        guides = ttk.Menubutton(start, text='Tutorials')
        guides.configure(menu=studio_help.tutorials(app, guides))
        guides.pack(fill='x', pady=2)
        browse = ttk.Button(start, text='Browse examples')
        browse.configure(command=lambda: examples.tk_popup(
            browse.winfo_rootx(), browse.winfo_rooty()+browse.winfo_height()))
        browse.pack(fill='x', pady=2)
        ttk.Button(start, text='Getting started', command=lambda: studio_help.manual(
            app, section='try-a-program-without-a-project')).pack(fill='x', pady=2)
        ttk.Button(start, text='Studio manual', command=lambda: studio_help.manual(app)).pack(fill='x', pady=2)
        ttk.Separator(columns, orient='vertical').pack(side='left', fill='y', padx=32)
        self.history = ttk.Frame(columns)
        self.history.pack(side='left', fill='both', expand=True)

    def start_project(self, target):
        """Suggest a runnable starter without changing saved defaults."""
        wizard = Wizard(self.app)
        wizard.target.set(target)
        wizard.mode.set('Debug')
        wizard.template.set('Blink LED' if target == PICO_SIM_TARGET else 'Multi-file application')

    def refresh(self):
        for child in self.history.winfo_children():
            child.destroy()
        ttk.Label(self.history, text='Start a project', font=('TkDefaultFont', 14, 'bold')).pack(anchor='w')
        for label, target in [('Create a desktop project…', 'Desktop VM'),
                              ('Simulate a Pico 2…', PICO_SIM_TARGET)]:
            ttk.Button(self.history, text=label, style='Run.TButton',
                       command=lambda board=target: self.start_project(board)).pack(anchor='w', pady=3)
        ttk.Label(self.history, text='Simulation needs no board. For USB setup, use the connection guide.',
                  wraplength=340).pack(anchor='w', pady=4)
        ttk.Button(self.history, text='Connect a physical Pico 2…',
                   command=lambda: studio_monitor.connect(self.app)).pack(anchor='w', pady=4)
        self.demo = ttk.Button(self.history, text='Open thermometer',
                               command=lambda: self.app.example('thermometer'))
        self.demo.pack(anchor='w')
        for label, topic, section in studio_help.simulator_guides():
            ttk.Button(self.history, text=label, command=lambda t=topic, s=section:
                       studio_help.manual(self.app, t, s)).pack(anchor='w', pady=2)
        ttk.Button(self.history, text='Set up Studio…', command=self.setup).pack(anchor='w', pady=6)
        for title, items, document in [('Recent files', self.app.file_paths, True),
                                       ('Recent projects', self.app.paths, False)]:
            ttk.Label(self.history, text=title, font=('TkDefaultFont', 12, 'bold')).pack(
                anchor='w', pady=(6, 8))
            if not items:
                message = 'Files you open or save will appear here.' if document else 'No recent projects.'
                ttk.Label(self.history, text=message, foreground=self.app.theme['muted']).pack(
                    anchor='w', pady=(0, 20))
            for path in items[:3]:
                parts = path.parts[-3:]
                label = '/'.join(parts) if len(parts) <= 2 else '…/' + '/'.join(parts)
                if len(label) > 45:
                    label = '…' + label[-44:]
                ttk.Button(self.history, text=label, command=lambda p=path, d=document:
                           self.app.open_recent(p, d)).pack(fill='x', pady=2)
            ttk.Frame(self.history, height=10).pack()

    def setup(self):
        """Allow first-run choices without a mandatory setup wizard."""
        try:
            options = defaults()
            current = target_name(options.get('board', 'vm'))
        except (ValueError, OSError, StopIteration) as error:
            messagebox.showerror('Project defaults', str(error))
            return
        dialog = Preferences(self.app)
        dialog.title('Set up Studio')
        row = ttk.Frame(dialog.projects)
        row.pack(fill='x', pady=8)
        ttk.Label(row, text='New project target').pack(side='left')
        choice = ttk.Combobox(row, values=list(TARGETS), state='readonly')
        choice.set(current)
        choice.pack(side='right')

        def save_target():
            options['board'] = TARGETS[choice.get()]
            save_json(user_directory()/'settings.json', options)

        dialog.save_target = save_target

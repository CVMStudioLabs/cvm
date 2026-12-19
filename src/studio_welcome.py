"""Startup actions and private recent paths, separate from the editor panes."""
from tkinter import ttk

import studio_help
from studio_settings import Wizard


class Welcome(ttk.Frame):
    def __init__(self, app, examples):
        super().__init__(app.root)
        self.app = app
        header = ttk.Frame(self, padding=(32, 16), style='Welcome.TFrame')
        style = ttk.Style(self)
        style.configure('Welcome.TFrame', background=app.theme['header'])
        header.pack(fill='x')
        ttk.Label(header, text='CVM  /  STUDIO', font=('TkDefaultFont', 13, 'bold'),
                  foreground=app.theme['header_accent'], background=app.theme['header']).pack(anchor='w')
        columns = ttk.Frame(self, padding=(32, 18))
        columns.pack(fill='both', expand=True)
        start = ttk.Frame(columns)
        start.pack(side='left', anchor='n', fill='y')
        ttk.Label(start, text='Start coding', font=('TkDefaultFont', 18, 'bold')).pack(anchor='w')
        ttk.Label(start, text='Run a C file directly on the Desktop VM.',
                  foreground=app.theme['muted']).pack(anchor='w', pady=(6, 16))
        for title, fn in [('New file', app.new_file), ('Open file…', app.open),
                          ('New project…', lambda: Wizard(app)), ('Open project…', app.open_project)]:
            button = ttk.Button(start, text=title, command=fn,
                                style='Run.TButton' if title == 'New file' else 'TButton')
            button.pack(fill='x', pady=2)
        ttk.Separator(start).pack(fill='x', pady=12)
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

    def refresh(self):
        for child in self.history.winfo_children():
            child.destroy()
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

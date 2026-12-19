"""Project preferences for CVM Studio. All changes stay local until Save."""
import json
import re
import tkinter as tk
from tkinter import filedialog, messagebox, ttk
from pathlib import Path

from cvmproject import SDK, catalog, unique, require, user_directory, read_settings
from studio_session import save_json

TARGETS = {'Desktop VM': 'vm', 'Feather RP2350': 'sim-feather', 'Pico 2': 'sim-pico2',
           'STM32 F446RE': 'sim-f446re', 'Generic simulator': 'sim'}


def load_theme(path=None, base=None):
    """Merge a small, data-only override with the SDK palette."""
    palette = dict(base) if base else json.loads((SDK/'themes/light.json').read_text(encoding='utf-8'))
    if path is not None:
        require(path.stat().st_size <= 16384, 'Theme file is too large')
        overrides = json.loads(path.read_text(encoding='utf-8'), object_pairs_hook=unique)
        require(isinstance(overrides, dict) and overrides.keys() <= palette.keys(),
                'Unknown theme property. See themes/light.json for supported keys.')
        palette.update(overrides)
    for key, value in palette.items():
        if key == 'font_size':
            require(type(value) is int and 8 <= value <= 24, 'font_size must be 8 to 24')
        else:
            require(isinstance(value, str) and re.fullmatch('#[0-9a-fA-F]{6}', value),
                    'Expected #RRGGBB for ' + key)
    return palette


def target_name(board):
    return next(name for name, target in TARGETS.items() if target == board)


def scroll_body(parent, background, width, height):
    # Keep controls at their natural height, even with large system fonts.
    canvas = tk.Canvas(parent, width=width, height=height, highlightthickness=0,
                       bg=background)
    bar = ttk.Scrollbar(parent, command=canvas.yview)
    bar.pack(side='right', fill='y')
    canvas.configure(yscrollcommand=bar.set)
    canvas.pack(fill='both', expand=True)
    body = ttk.Frame(canvas)
    item = canvas.create_window(0, 0, window=body, anchor='nw')
    canvas.bind('<Configure>', lambda ev: canvas.itemconfigure(item, width=ev.width))
    body.bind('<Configure>', lambda ev: canvas.configure(scrollregion=canvas.bbox('all')))

    def reveal(event):
        widget = event.widget
        if not str(widget).startswith(str(body) + '.') or not widget.winfo_ismapped():
            return
        y = widget.winfo_rooty() - canvas.winfo_rooty()
        if y < 0 or y + widget.winfo_height() > canvas.winfo_height():
            canvas.yview_moveto((canvas.canvasy(0) + y) / max(body.winfo_height(), 1))

    window = parent.winfo_toplevel()
    binding = window.bind('<FocusIn>', reveal, add='+')
    body.bind('<Destroy>', lambda event: window.unbind('<FocusIn>', binding))
    return body


class Settings(tk.Toplevel):
    def __init__(self, app):
        super().__init__(app.root)
        self.app = app
        self.session = app.session
        self.transient(app.root)
        self.title('Project Settings — ' + self.session.path.parent.name)
        self.geometry('760x550')
        self.minsize(620, 470)
        self.bind('<Escape>', lambda event: self.destroy())
        self.config_data = data = self.session.data
        build = data.get('build', {})
        flags = build.get('flags', [])
        self.inputs = {}
        self.flags = {}
        buttons = ttk.Frame(self, padding=12)
        buttons.pack(side='bottom', fill='x')
        ttk.Button(buttons, text='Save settings', command=self.apply,
                   style='Run.TButton').pack(side='right')
        ttk.Button(buttons, text='Cancel', command=self.destroy).pack(side='right', padx=8)
        ttk.Button(buttons, text='Save as new project defaults',
                   command=self.save_defaults).pack(side='left')
        self.tabs = ttk.Notebook(self)
        self.tabs.pack(fill='both', expand=True, padx=12, pady=(12, 0))
        general = self.page('General')
        ttk.Label(general, text='Current settings: ' + str(self.session.local), wraplength=540).pack(anchor='w', pady=10)
        self.target = self.select(general, 'Execution target', list(TARGETS),
                                  target_name(data['board']))
        self.mode = self.select(general, 'Build type', ['Debug', 'Release'],
                                self.session.plan.build_type)
        ttk.Label(general, text='Debug includes source information. Release uses -O2.\n'
                  'Desktop VM runs locally with standard input and output.\n'
                  'Board simulators add virtual peripherals.\n\n'
                  'Change project membership from the Files menu.\n'
                  'All paths are relative to the project JSON directory.',
                  justify='left').pack(anchor='w', pady=15)
        compiler = self.page('Compiler')
        opt = next((f for f in reversed(flags) if f in ('-O0', '-O1')), '-O0')
        self.optimization = self.select(compiler, 'Debug optimization', ['-O0', '-O1'], opt)
        for flag, title in [('-Wall', 'Enable warnings'), ('-Wshadow', 'Warn on shadowing'),
                            ('-Werror', 'Treat warnings as errors')]:
            self.check(compiler, flag, title, flags)
        self.lines(compiler, 'includes', 'Header search paths', build, 'directory')
        execution = self.page('Execution')
        self.lines(execution, 'defines', 'Definitions, one NAME or NAME=value per line', build)
        self.limits = {}
        for key, label in [('output', 'Output stem (e.g. build/app)'), ('budget', 'Run instruction budget'),
                           ('ram', 'RAM bytes'), ('registers', 'Register words'), ('frames', 'Frames')]:
            row = ttk.Frame(execution)
            row.pack(fill='x', pady=5)
            ttk.Label(row, text=label).pack(side='left')
            box = self.limits[key] = ttk.Entry(row, width=26)
            box.pack(side='right')
            box.insert(0, str(data.get('execution', {}).get(key, '')))
        ttk.Label(execution, text='Leave blank for defaults. Debug and Release have separate folders.').pack()
        linker = self.page('Linker')
        fmt = next((f for f in reversed(flags) if f in ('-mcvm1', '-mcvm2')), '-mcvm2')
        self.image = self.select(linker, 'Image format', ['-mcvm2', '-mcvm1'], fmt)
        self.check(linker, '--gc-sections', 'Discard unused sections', flags)
        self.lines(linker, 'library_paths', 'Library search paths', build, 'directory')
        self.defaults = tk.BooleanVar(self, 'libraries' not in build)
        ttk.Checkbutton(linker, text='Use target defaults (guest on desktop, peripherals on boards)',
                        variable=self.defaults, command=self.library_state).pack(anchor='w')
        ttk.Button(linker, text='Add math library', command=lambda: self.add_library('m')).pack(anchor='w')
        fixed = ttk.Frame(linker)
        fixed.pack(anchor='w')
        ttk.Button(fixed, text='Add fixed-point library', command=self.add_fixed).pack(side='left')
        ttk.Button(fixed, text='Use HAL fixed point',
                   command=lambda: self.add_library('fixed_hal')).pack(side='left')
        self.lines(linker, 'libraries', 'Library names in link order', build)
        self.library_state()
        sim = self.page('Simulator')
        self.models = catalog(SDK)
        self.devices = {}
        for name, model in self.models.items():
            self.devices[name] = tk.BooleanVar(self, name in data['devices'])
            label = model['name']
            if name != 'ssd1306':
                label += '    0x%02x' % model['address']
            ttk.Checkbutton(sim, text=label,
                            variable=self.devices[name]).pack(anchor='w')
        default_address = 0x3c if 'ssd1306' in data['devices'] else 0x3d
        self.oled = self.select(sim, 'OLED address', ['0x3c', '0x3d'],
                                hex(data.get('oled_address') or default_address))
        self.trace = tk.StringVar(self, data['trace'] or '')
        row = ttk.Frame(sim)
        row.pack(fill='x', pady=10)
        ttk.Label(row, text='Replay trace').pack(side='left')
        ttk.Entry(row, textvariable=self.trace).pack(side='left', fill='x', expand=True, padx=6)
        ttk.Button(row, text='Browse…', command=self.choose_trace).pack(side='right')
        self.lines(sim, 'pins', 'Reserved pins (0–31)', data)
        self.lines(sim, 'requires', 'Required HAL services', data)
        ttk.Label(sim, text='Leave this page empty for Desktop VM.').pack(anchor='w')
        self.grab_set()

    def page(self, name):
        frame = ttk.Frame(self.tabs)
        self.tabs.add(frame, text=name)
        page = scroll_body(frame, self.app.theme['background'], 540, 320)
        page.configure(padding=16)
        return page

    def select(self, parent, label, values, current):
        row = ttk.Frame(parent)
        row.pack(fill='x', pady=6)
        ttk.Label(row, text=label, width=22).pack(side='left')
        var = tk.StringVar(self, current)
        ttk.Combobox(row, values=values, state='readonly', textvariable=var).pack(side='left')
        return var

    def check(self, page, flag, label, flags):
        self.flags[flag] = tk.BooleanVar(self, flag in flags)
        ttk.Checkbutton(page, text=label + '  (' + flag + ')',
                        variable=self.flags[flag]).pack(anchor='w', pady=2)

    def lines(self, page, key, label, data, browse=None):
        row = ttk.Frame(page)
        row.pack(fill='x', pady=(6, 3))
        ttk.Label(row, text=label + '  ·  one per line').pack(side='left')
        if browse:
            ttk.Button(row, text='Add directory…',
                       command=lambda: self.directory(key)).pack(side='right')
        box = tk.Text(page, bg=self.app.theme['panel'], fg=self.app.theme['text'],
                      insertbackground=self.app.theme['text'], height=3, width=30, wrap='none', relief='solid', borderwidth=1)
        box.pack(fill='both', expand=True, pady=(0, 5))
        box.insert('1.0', '\n'.join(map(str, data.get(key, []))))
        self.inputs[key] = box

    def add_fixed(self):
        self.add_library('fixed')

    def add_library(self, name):
        if self.defaults.get():
            names = ['guest' if TARGETS[self.target.get()] == 'vm' else 'peripherals']
        else:
            names = self.entries('libraries')
        # These archives export the same symbols. Keep their link position.
        if name in ('fixed', 'fixed_hal'):
            other = 'fixed_hal' if name == 'fixed' else 'fixed'
            if other in names and name not in names:
                names[names.index(other)] = name
            names = [item for item in names if item != other]
        if name not in names:
            names.append(name)
        self.defaults.set(False)
        self.library_state()
        box = self.inputs['libraries']
        box.delete('1.0', 'end')
        box.insert('1.0', '\n'.join(names))

    def library_state(self):
        self.inputs['libraries'].configure(state='disabled' if self.defaults.get() else 'normal')

    def relative(self, name):
        try:
            return Path(name).resolve().relative_to(self.session.path.parent).as_posix()
        except ValueError:
            messagebox.showerror('Project path', 'Choose a path within the project.', parent=self)

    def directory(self, key):
        name = filedialog.askdirectory(parent=self, initialdir=self.session.path.parent)
        path = name and self.relative(name)
        if path:
            box = self.inputs[key]
            box.insert('end', ('\n' if box.get('1.0', 'end-1c') else '') + path)

    def choose_trace(self):
        name = filedialog.askopenfilename(parent=self, initialdir=self.session.path.parent,
                                          filetypes=[('Replay', '*.trace')])
        path = name and self.relative(name)
        if path:
            self.trace.set(path)

    def entries(self, key):
        return [s.strip() for s in self.inputs[key].get('1.0', 'end').splitlines() if s.strip()]

    def save_defaults(self):
        path = user_directory()/'settings.json'
        if not messagebox.askyesno('New project defaults',
                'Save target, build type and compiler flags for new projects?\n' + str(path),
                parent=self):
            return
        try:
            settings = read_settings(path) if path.exists() else {}
            settings.update(board=TARGETS[self.target.get()], build_type=self.mode.get())
            settings.setdefault('build', {})['flags'] = self.selected_flags()
            save_json(path, settings)
        except (ValueError, OSError) as error:
            messagebox.showerror('New project defaults', str(error), parent=self)

    def selected_flags(self):
        flags = [self.optimization.get(), self.image.get()]
        if '-std=c89' in self.config_data.get('build', {}).get('flags', []):
            flags.append('-std=c89')
        flags.extend(name for name, var in self.flags.items() if var.get())
        return flags

    def apply(self):
        data = self.config_data.copy()
        build = data.get('build', {}).copy()
        build.update(flags=self.selected_flags(), includes=self.entries('includes'),
                     library_paths=self.entries('library_paths'))
        if self.defaults.get():
            build.pop('libraries', None)
        else:
            build['libraries'] = self.entries('libraries')
        try:
            build['defines'] = self.entries('defines')
            data['execution'] = {k: v.get().strip() if k == 'output' else int(v.get())
                                 for k, v in self.limits.items() if v.get().strip()}
            data.update(board=TARGETS[self.target.get()], build_type=self.mode.get(),
                        build=build, pins=[int(p) for p in self.entries('pins')],
                        trace=self.trace.get().strip() or None, requires=self.entries('requires'),
                        devices={k: self.models[k]['version'] for k, v in self.devices.items()
                                 if v.get()})
            data['oled_address'] = int(self.oled.get(), 16) if 'ssd1306' in data['devices'] else None
            self.session.update(data)
        except (ValueError, TypeError, OSError) as error:
            messagebox.showerror('Cannot save project', str(error), parent=self)
            return
        self.app.settings()
        self.app.status.set('Project settings saved')
        self.destroy()


class Wizard(tk.Toplevel):
    """Choose a starter, then edit the working copy's local settings."""
    def __init__(self, app):
        from studio_session import EXAMPLES
        super().__init__(app.root)
        self.title('New project')
        self.transient(app.root)
        self.app = app
        choices = {'empty': ('Empty Desktop VM source', None),
                   'defaults': ('Use saved defaults', None),
                   'sources': ('Copy existing C files and headers', None), **EXAMPLES}
        self.names = list(choices)
        self.list = tk.Listbox(self, width=56, height=len(self.names), exportselection=False)
        for name, (description, _) in choices.items():
            self.list.insert('end', name + '   ·   ' + description)
        self.list.pack(padx=16, pady=12)
        self.list.selection_set(self.names.index('desktop'))
        ttk.Button(self, text='Choose new folder…', command=self.choose).pack(pady=10)
        self.grab_set()

    def choose(self):
        from studio_session import create, new_project, import_project
        if not self.list.curselection():
            return
        name = self.names[self.list.curselection()[0]]
        if name == 'sources':
            paths = filedialog.askopenfilenames(parent=self, title='Copy sources into a new project',
                                                filetypes=[('C files', '*.c *.h')])
            if not paths:
                return
        folder = self.app.choose_project_folder(self, name)
        if folder and self.app.confirm():
            try:
                if name == 'defaults':
                    path = new_project(Path(folder))
                elif name in ('empty', 'sources'):
                    selected = [('main.c', b'')] if name == 'empty' else [
                        (Path(p).name, Path(p).read_bytes()) for p in paths]
                    path = import_project(Path(folder), selected)
                else:
                    path = create(name, Path(folder))
            except (OSError, ValueError, TypeError, KeyError) as error:
                messagebox.showerror('New project', str(error), parent=self)
                return
            self.destroy()
            self.app.load(path, confirmed=True)
            if self.app.session and self.app.session.path == path.resolve():
                self.app.preferences()

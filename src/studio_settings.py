"""Project preferences for CVM Studio. All changes stay local until Save."""
from cvmproject import SOURCE_FILTER, CAPABILITIES, default_libraries
import json
import os
import re
import tkinter as tk
from tkinter import filedialog, messagebox, ttk
from pathlib import Path

from cvmproject import SDK, catalog, unique, require, user_directory, read_settings
from studio_session import save_json

PICO_SIM_TARGET = 'Pico 2 (Simulator)'
TARGETS = {'Desktop VM': 'vm', 'Feather RP2350': 'sim-feather', PICO_SIM_TARGET: 'sim-pico2',
           'ESP32-P4 (Simulator)': 'sim-esp32p4', 'STM32 F446RE': 'sim-f446re', 'Generic simulator': 'sim'}


# The USB route uses the same guest ABI and verifier as the simulator.
# Only open workspaces can opt into hardware. Never share it as a default.
USB_TARGET = 'Pico 2 (Hardware)'
WORKSPACE_TARGETS = {**TARGETS, USB_TARGET: 'sim-pico2'}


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


def target_name(board, usb=False):
    if usb:
        return USB_TARGET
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
        shared = json.loads(self.session.manifest.saved)
        overrides = [key for key in data if data[key] != shared.get(key)]
        ttk.Label(general, text='Local differences: ' + (', '.join(overrides) or 'none'),
                  wraplength=520).pack(anchor='w')
        self.target = self.select(general, 'Execution target', list(WORKSPACE_TARGETS),
                                  target_name(data['board'], self.session.plan.usb))
        self.mode = self.select(general, 'Build type', ['Debug', 'Release'],
                                self.session.plan.build_type)
        ttk.Label(general, text='Debug includes source information. Release uses -O2.\n'
                  'Desktop VM runs locally with standard input and output.\n'
                  'Board simulators add virtual peripherals.\n\n'
                  'Use Project to manage files or save the shared configuration.\n'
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
        ttk.Checkbutton(linker, text='Use target and language defaults',
                        variable=self.defaults, command=self.library_state).pack(anchor='w')
        ttk.Button(linker, text='Add math library', command=lambda: self.add_library('m')).pack(anchor='w')
        fixed = ttk.Frame(linker)
        fixed.pack(anchor='w')
        ttk.Button(fixed, text='Add fixed-point library', command=self.add_fixed).pack(side='left')
        ttk.Button(fixed, text='Use HAL fixed point',
                   command=lambda: self.add_library('fixed_hal')).pack(side='left')
        self.lines(linker, 'libraries', 'Library names in link order', build)
        self.target.trace_add('write', self.library_state)
        self.library_state()
        sim = self.page('Hardware')
        self.hardware = ttk.Label(sim, wraplength=490)
        self.hardware.pack(anchor='w', pady=5)
        ttk.Button(sim, text='Detect devices from C includes and BASIC calls',
                   command=self.detect_devices).pack(anchor='w', pady=5)
        self.models = catalog(SDK)
        self.devices = {}
        for name, model in self.models.items():
            self.devices[name] = tk.BooleanVar(self, name in data['devices'])
            label = model['name'] + '   ·   I²C'
            if name != 'ssd1306':
                label += '    0x%02x' % model['address']
            ttk.Checkbutton(sim, text=label,
                            variable=self.devices[name]).pack(anchor='w')
            ttk.Label(sim, text='    <%s>   ·   %s' % (model['header'], model['version'])
                      ).pack(anchor='w')
        default_address = 0x3c if 'ssd1306' in data['devices'] else 0x3d
        self.oled = self.select(sim, 'OLED address', ['0x3c', '0x3d'],
                                hex(data.get('oled_address') or default_address))
        for option in [self.target, self.oled, *self.devices.values()]:
            option.trace_add('write', self.hardware_status)
        self.hardware_status()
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

    def hardware_status(self, *args):
        board = self.target.get()
        title = board + ('   ·   GP25 LED   ·   I²C0 GP4/GP5' if board in (PICO_SIM_TARGET, USB_TARGET) else '')
        active = [k for k, v in self.devices.items() if v.get()]
        if active and board == 'Desktop VM':
            detail = 'Select a board to use simulated devices.'
        elif active:
            detail = 'Driver library: peripherals. ' + ', '.join(
                k.upper() + ' ' + (self.oled.get() if k == 'ssd1306'
                                   else hex(self.models[k]['address'])) for k in active)
        else:
            detail = 'No external devices selected.'
        self.hardware.configure(text=title + '\n' + detail)

    def detect_devices(self):
        """Suggest catalog entries from literal includes in project buffers."""
        if self.target.get() == 'Desktop VM':
            messagebox.showinfo('Hardware', 'Select a board on General first.', parent=self)
            return
        from studio_basic import required_devices
        required = required_devices(self.session.buffers)
        headers = set()
        for buf in self.session.buffers:
            if buf.path.suffix == '.bas':
                continue
            headers.update(re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', buf.text, re.M))
        if 'displays/graphics.h' in headers:
            required.add('ssd1306')
        for key, model in self.models.items():
            if key in required or model['header'] in headers:
                self.devices[key].set(True)
        if any(v.get() for v in self.devices.values()):
            self.add_library('peripherals')
        if 'fixed.h' in headers and 'fixed_hal' not in self.entries('libraries'):
            self.add_fixed()
        self.hardware.configure(text=self.hardware.cget('text') + '\nReview libraries on Linker before saving.')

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
            names = self.default_names()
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

    def default_names(self):
        return default_libraries(WORKSPACE_TARGETS[self.target.get()], self.session.plan.sources)

    def library_state(self, *args):
        if self.defaults.get():
            box = self.inputs['libraries']
            box.configure(state='normal')
            box.delete('1.0', 'end')
            box.insert('1.0', '\n'.join(self.default_names()))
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
        if self.target.get() == USB_TARGET:
            messagebox.showinfo('New project defaults',
                'USB is a local project choice. Select Pico 2 (Simulator) to save simulator defaults.', parent=self)
            return
        path = user_directory()/'settings.json'
        if not messagebox.askyesno('New project defaults',
                'Save target, build type and compiler flags for new projects?\n' + str(path),
                parent=self):
            return
        try:
            settings = read_settings(path) if path.exists() else {}
            settings.update(board=WORKSPACE_TARGETS[self.target.get()], build_type=self.mode.get())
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
            if self.target.get() == USB_TARGET:
                data['usb'] = True
            else:
                data.pop('usb', None)
            data.update(board=WORKSPACE_TARGETS[self.target.get()], build_type=self.mode.get(),
                        build=build, pins=[int(p) for p in self.entries('pins')],
                        trace=self.trace.get().strip() or None, requires=self.entries('requires'),
                        devices={k: self.models[k]['version'] for k, v in self.devices.items()
                                 if v.get()})
            data['oled_address'] = int(self.oled.get(), 16) if 'ssd1306' in data['devices'] else None
            if data['devices']:
                require('peripherals' in build.get('libraries', ['peripherals']),
                        'Selected devices need peripherals. Add it on Linker or use target defaults.')
            self.session.update(data)
        except (ValueError, TypeError, OSError) as error:
            messagebox.showerror('Cannot save project', str(error), parent=self)
            return
        self.app.settings()
        self.app.status.set('Project settings saved')
        self.destroy()


OLED_STARTERS = {'OLED graphics': 'graphics', 'OLED numeric readout': 'readout',
                 'Blank graphics application': 'canvas'}

PICO_STARTERS = {'Blink LED': 'blink', 'Virtual timer': 'timer',
                 'Temperature sensor': 'tmp102', 'OLED display': 'ssd1306',
                 'Digital thermometer': 'thermometer', **OLED_STARTERS}


class Wizard(tk.Toplevel):
    """Create an independent project with explicit destination and target."""
    def __init__(self, app):
        from studio_session import EXAMPLES, defaults
        from studio_workspace import project_directory
        super().__init__(app.root)
        self.title('New project')
        self.transient(app.root)
        self.app = app
        try:
            options = defaults()
        except (ValueError, OSError):
            options = {}
        self.name = tk.StringVar()
        self.location = tk.StringVar(value=str(project_directory(app.prefs['project_directory'])))
        self.suggested = ''
        self.suggest_name()
        self.location.trace_add('write', self.suggest_name)
        self.target = tk.StringVar(value=next((key for key, board in TARGETS.items()
                                              if board == options.get('board')), 'Desktop VM'))
        self.mode = tk.StringVar(value=options.get('build_type', 'Debug'))
        languages = ('C', 'BASIC') if CAPABILITIES.get('structured_basic') and 'basic' in EXAMPLES else ('C',)
        preferred = app.prefs.get('project_language', 'Last used')
        if preferred == 'Last used':
            preferred = app.history.get('project_language', 'C')
        self.language = tk.StringVar(value=preferred if preferred in languages else 'C')
        self.template = tk.StringVar(value='Single-file application')
        self.example = tk.StringVar(value='parts')
        body = ttk.Frame(self, padding=18)
        body.pack(fill='both', expand=True)
        body.columnconfigure(1, weight=1)
        self.labels = {}
        self.fields = {}
        for row, (label, var, choices) in enumerate([
                ('Project name', self.name, None), ('Location', self.location, None),
                ('Target', self.target, tuple(WORKSPACE_TARGETS)),
                ('Build type', self.mode, ('Debug', 'Release')),
                ('Language', self.language, languages),
                ('Template', self.template, ('Single-file application', 'Multi-file application',
                                             'Empty project', 'Import existing files', 'Copy an example')),
                ('Example', self.example, tuple(EXAMPLES))]):
            self.labels[label] = ttk.Label(body, text=label)
            self.labels[label].grid(row=row, column=0, sticky='w', padx=6)
            field = (ttk.Combobox(body, values=choices, state='readonly', width=35, textvariable=var)
                     if choices else ttk.Entry(body, width=37, textvariable=var))
            field.grid(row=row, column=1, pady=5, sticky='ew')
            self.fields[label] = field
        ttk.Button(body, text='Browse…', command=self.browse).grid(row=1, column=2, padx=6)
        self.preview = ttk.Label(body, wraplength=460, justify='left')
        self.language_heading = ttk.Label(body, font=('TkDefaultFont', 11, 'bold'))
        self.language_heading.grid(row=7, column=0, columnspan=3, sticky='w', pady=(8, 2))
        self.preview.grid(row=8, column=0, columnspan=3, sticky='w')
        self.hint = ttk.Label(body, wraplength=436)
        self.hint.grid(row=9, column=0, columnspan=3, sticky='w', pady=12)
        self.destination = ttk.Label(body, wraplength=460, justify='left')
        self.destination.grid(row=10, column=0, columnspan=3, sticky='w')
        self.validation = ttk.Label(body, wraplength=460, justify='left', font=('TkDefaultFont', 10, 'bold'))
        self.validation.grid(row=11, column=0, columnspan=3, sticky='w')
        actions = ttk.Frame(body)
        actions.grid(row=12, column=0, columnspan=3, sticky='e')
        ttk.Button(actions, text='Cancel', command=self.destroy).pack(side='left', padx=6)
        self.create_button = ttk.Button(actions, text='Create', command=self.choose)
        self.create_button.pack(side='left')
        self.help_button = ttk.Button(body, text='Help', command=self.explain)
        self.help_button.grid(row=12, column=0, sticky='w', padx=6)
        self.bind('<F1>', self.explain)
        self.templates = tuple(self.fields['Template']['values'])
        self.name.trace_add('write', self.update_preview)
        self.name.trace_add('write', self.check_destination)
        self.location.trace_add('write', self.check_destination)
        self.check_destination()
        self.mode.trace_add('write', self.update_preview)
        self.starters = {}
        self.starter_key = None
        self.language.trace_add('write', self.adjust)
        self.template.trace_add('write', self.adjust)
        self.target.trace_add('write', self.adjust)
        self.example.trace_add('write', self.adjust)
        self.adjust()
        self.bind('<Escape>', lambda event: self.destroy())
        self.grab_set()
        self.fields['Project name'].selection_range(0, 'end')
        self.fields['Project name'].focus_set()

    def adjust(self, *args):
        kind = self.template.get()
        key = (self.target.get(), self.language.get())
        if key != self.starter_key:
            self.starter_key = key
            kind = self.starters.get(key, kind)
        pico = self.target.get() in (PICO_SIM_TARGET, USB_TARGET)
        from studio_session import EXAMPLES
        choices = self.templates + (tuple(PICO_STARTERS) if pico else ())
        if self.language.get() == 'BASIC':
            choices = self.templates + (('Blink LED', 'TMP102 thermometer', *OLED_STARTERS) if pico else ())
        available = tuple(key for key in EXAMPLES if key.startswith('basic') == (self.language.get() == 'BASIC'))
        self.fields['Example'].configure(values=available)
        if available and self.example.get() not in available:
            self.example.set(available[0])
        self.fields['Template'].configure(values=choices)
        if kind not in choices:
            kind = 'Single-file application'
        # A compatible starter inherited from Welcome or another language
        # is a real choice too. Leave untouched generic defaults flexible.
        if kind != 'Single-file application' or (
                args and args[0] == str(self.template) and kind == self.template.get()):
            self.starters[key] = kind
        if kind != self.template.get():
            self.template.set(kind)
        example = kind == 'Copy an example'
        for name in ('Target', 'Build type'):
            for widget in (self.labels[name], self.fields[name]):
                if example:
                    widget.grid_remove()
                else:
                    widget.grid()
        for widget in (self.labels['Example'], self.fields['Example']):
            if example:
                widget.grid()
            else:
                widget.grid_remove()
        self.update_preview()
        for key, enabled in [('Example', example), ('Build type', not example),
                             ('Target', not example)]:
            self.fields[key].configure(state='readonly' if enabled else 'disabled')
        self.hint.configure(text={
            'Multi-file application': ('Convert minutes to seconds in main.c, convert.c and convert.h.'
                                       if self.target.get() == 'Desktop VM' else
                                       'Build a counter in main.c, counter.c and counter.h.'),
            'Import existing files': 'After Create, select Sources and headers to copy.',
            'Empty project': 'Start with a blank main.c on the selected target.',
            'Copy an example': 'Uses the target and build settings supplied with the example.',
            **{label: 'Start with simulated Pico 2 devices and drivers.'
               for label in PICO_STARTERS}
        }.get(kind, 'Create a new directory containing a runnable greeting.'))

        if self.language.get() == 'BASIC':
            self.hint.configure(text={
                'Multi-file application': 'Call twice(21) in main.bas and step into twice.bas.',
                'Single-file application': 'Print a greeting from main.bas.',
                **dict.fromkeys(OLED_STARTERS, 'Draw on a 128 × 64 SSD1306.'),
                'TMP102 thermometer': 'Read the simulated TMP102 at 23 degrees Celsius.',
                'Blink LED': 'For the BASIC tutorial, check that the starter file is blink.bas.',
                'Empty project': 'Start with a blank main.bas.',
                'Import existing files': 'Select the primary .bas source first. C helpers are welcome.',
                'Copy an example': 'Copy BASIC sources with their example target and settings.'
            }[kind])
        if not example and self.target.get() == 'ESP32-P4 (Simulator)':
            self.hint.configure(text='Virtual LED on OUT1 and button on IN0. No physical pins or USB connection.')
        if not example and self.target.get() == USB_TARGET:
            self.hint.configure(text="Build offline. Run and Debug use USB and the resident monitor. "
                                     "Blink LED needs only the Pico 2. Connect any other required devices first.")

        if kind in OLED_STARTERS:
            detail = {'graphics': 'Draw shapes, text and a bitmap.',
                      'readout': 'Format sample data without a sensor.',
                      'canvas': 'The screen stays blank until you add a drawing call.'}
            self.hint.configure(text=detail[OLED_STARTERS[kind]] +
                                ' SSD1306 at 0x3D. Change it in Project settings → Hardware.')

    def update_preview(self, *args):
        """Describe the starter without creating files or opening a file picker."""
        from studio_session import EXAMPLES
        kind = self.template.get()
        basic = self.language.get() == 'BASIC'
        summary = f'{self.target.get()}  ·  {self.language.get()}  ·  {self.mode.get()}'
        if kind == 'Import existing files':
            files = 'files selected after Create'
        elif kind == 'Copy an example':
            summary = 'Target and build settings from the example'
            files = EXAMPLES[self.example.get()][0]
        elif kind == 'Multi-file application':
            if basic:
                files = 'main.bas, twice.bas'
            elif self.target.get() == 'Desktop VM':
                files = 'main.c, convert.c, convert.h'
            else:
                files = 'main.c, counter.c, counter.h'
        elif kind in OLED_STARTERS:
            files = OLED_STARTERS[kind] + ('.bas' if basic else '.c')
        elif basic:
            files = {'Blink LED': 'blink.bas', 'TMP102 thermometer': 'thermometer.bas'}.get(kind, 'main.bas')
        elif kind == 'Empty project':
            files = 'main.c'
        else:
            key = PICO_STARTERS.get(kind, 'desktop' if self.target.get() == 'Desktop VM' else 'hello')
            files = Path(EXAMPLES[key][1]).name
            if key == 'thermometer':
                files += ', thermometer.trace'
        heading = f'{self.language.get()}  ·  {kind}'
        if kind == 'Blink LED':
            heading += '  ·  ' + files
        self.language_heading.configure(text=heading)
        folder = self.name.get().strip() or '(project name)'
        self.preview.configure(text=f'{folder}/   project.json, {files}\n{summary}')

    def explain(self, event=None):
        """Keep the current modal form and its unsaved choices intact."""
        target = self.target.get()
        language = self.language.get()
        template = self.template.get()
        if template == 'Copy an example':
            setup = 'The example supplies the target and build settings.'
        else:
            destination = {
                'Desktop VM': 'Run locally in the VM on this computer.',
                PICO_SIM_TARGET: 'Simulate a Pico 2 on this computer. No board is needed.',
                USB_TARGET: 'Run on a physical Pico 2 with the resident monitor and a USB data cable.'
            }.get(target, 'Simulate this board locally without a USB connection.')
            setup = (f'{target} — {destination}\n\nDebug includes source information for '
                     'breakpoints and stepping. Release builds optimized code.')
        guidance = ('For the desktop tutorial choose Multi-file application. '
                    'For simulated Blink select Pico 2 (Simulator), then Blink LED.'
                    if language == 'BASIC' else
                    'Start with Single-file application for a greeting. For Blink, choose a Pico 2 target first.')
        messagebox.showinfo('New project help',
                            f'{setup}\n\n{language} · {template}\n{self.hint.cget("text")}\n\n'
                            f'{guidance}\n\nChoose an unused name. Studio creates a new folder '
                            'under Location. After creation, open Help → Tutorials for the full guides.',
                            parent=self)
        return 'break'

    def suggest_name(self, *args):
        """Change only the untouched default when the parent folder changes."""
        from studio_workspace import project_directory
        if self.name.get() != self.suggested:
            return
        try:
            parent = project_directory(self.location.get())
            candidate = 'MyProject'
            suffix = 2
            while (parent / candidate).exists() or (parent / candidate).is_symlink():
                candidate = 'MyProject%d' % suffix
                suffix += 1
        except (OSError, ValueError):
            return  # The user may be midway through entering a path.
        self.suggested = candidate
        self.name.set(candidate)

    def browse(self):
        path = filedialog.askdirectory(parent=self, initialdir=self.location.get())
        if path:
            self.location.set(path)

    def check_destination(self, *args):
        """Validate without creating directories. Recheck when Create is pressed."""
        from studio_workspace import project_directory
        name = self.name.get().strip()
        self.destination.configure(text='')
        try:
            require(name and name not in ('.', '..') and '/' not in name and
                    '\\' not in name and Path(name).name == name and
                    not any(ord(c) < 32 for c in name),
                    'Enter a project name without directories.')
            if os.name == 'nt':
                require(not any(c in name for c in '<>:"|?*') and not name.endswith('.')
                        and not (os.path.isreserved(name) if hasattr(os.path, 'isreserved') else Path(name).is_reserved()), 'Choose a valid Windows folder name.')
            parent = project_directory(self.location.get())
            folder = parent / name
            self.destination.configure(text=f'Destination: {folder}')
            require(not folder.exists() and not folder.is_symlink(),
                    'This destination already exists. Change Project name or Location.')
            ancestor = parent
            while not ancestor.exists() and ancestor != ancestor.parent:
                require(not ancestor.is_symlink(), 'Location contains a broken link.')
                ancestor = ancestor.parent
            require(ancestor.is_dir(), 'Location must be a directory.')
            require(os.access(ancestor, os.W_OK | os.X_OK), 'Choose a writable location.')
        except (OSError, ValueError) as error:
            self.validation.configure(text=str(error))
            self.create_button.state(['disabled'])
            return None
        self.validation.configure(text='')
        self.create_button.state(['!disabled'])
        return folder

    def choose(self):
        from studio_session import create, new_project
        kind = self.template.get()
        folder = self.check_destination()
        if folder is None:
            return
        try:
            sources = None
            if self.language.get() == 'BASIC' and kind not in ('Copy an example', 'Import existing files', *OLED_STARTERS):
                from studio_basic import starters
                sources = starters(kind, SDK)
            elif kind == 'Import existing files':
                paths = filedialog.askopenfilenames(parent=self, title='Copy sources and headers',
                                                    filetypes=[('Source files', SOURCE_FILTER)])
                if not paths:
                    return
                sources = [(Path(p).name, Path(p).read_bytes()) for p in paths]
                if self.language.get() == 'BASIC':
                    require(any(p.endswith('.bas') for p, _ in sources), 'Include a BASIC source.')
                    sources.sort(key=lambda item: not item[0].endswith('.bas'))
            elif kind == 'Empty project':
                sources = [('main.c', b'')]
            elif kind == 'Multi-file application':
                desktop = self.target.get() == 'Desktop VM'
                starter = SDK/('examples/desktop/converter' if desktop else 'examples/counter')
                module = 'convert' if desktop else 'counter'
                sources = [(n, (starter/n).read_bytes()) for n in ('main.c', module+'.c', module+'.h')]
            if not self.app.confirm():
                return
            if kind == 'Copy an example':
                path = create(self.example.get(), folder)
            elif kind in OLED_STARTERS:
                from studio_session import Session
                prefix = 'basic-' if self.language.get() == 'BASIC' else ''
                path = create(prefix + OLED_STARTERS[kind], folder)
                Session(path).configure(self.mode.get(), 'sim-pico2', usb=self.target.get() == USB_TARGET)
            elif kind == 'TMP102 thermometer' and self.language.get() == 'BASIC':
                from studio_session import Session
                path = create('basic-temperature', folder)
                Session(path).configure(self.mode.get(), 'sim-pico2', usb=self.target.get() == USB_TARGET)
            elif kind in PICO_STARTERS and self.language.get() == 'C':
                from studio_session import Session
                path = create(PICO_STARTERS[kind], folder)
                Session(path).configure(self.mode.get(), 'sim-pico2', usb=self.target.get() == USB_TARGET)
            else:
                path = new_project(folder, WORKSPACE_TARGETS[self.target.get()], self.mode.get(), sources)
                if self.target.get() == USB_TARGET:
                    from studio_session import Session
                    Session(path).configure(self.mode.get(), 'sim-pico2', usb=True)
        except (OSError, ValueError, TypeError, KeyError) as error:
            messagebox.showerror('New project', str(error), parent=self)
            return
        self.app.history['project_language'] = self.language.get()
        self.destroy()
        self.app.load(path, confirmed=True)


def share_configuration(app):
    """Preview the exact project file, including any user definitions."""
    session = app.session
    if app.job or not session or not session.project:
        return
    try:
        data = session.shared_data()
    except (ValueError, OSError, TypeError) as error:
        messagebox.showerror('Shared configuration', str(error))
        return
    dialog = tk.Toplevel(app.root)
    dialog.title('Save shared project configuration')
    dialog.transient(app.root)
    ttk.Label(dialog, text='Review the new project file for private paths and definitions.\n'
              'Local build type and execution preferences stay on this computer.',
              padding=10).pack(anchor='w')
    buttons = ttk.Frame(dialog, padding=8)
    buttons.pack(side='bottom', fill='x')
    from tkinter.scrolledtext import ScrolledText
    preview = ScrolledText(dialog, height=20, width=70)
    preview.insert('1.0', json.dumps(data, indent=2, ensure_ascii=False))
    preview.configure(state='disabled')
    preview.pack(fill='both', expand=True)

    def save():
        try:
            session.share(data)
        except (ValueError, OSError, TypeError) as error:
            messagebox.showerror('Shared configuration', str(error), parent=dialog)
            return
        app.status.set('Shared configuration saved to ' + session.path.name)
        dialog.destroy()

    ttk.Button(buttons, text='Save shared configuration', command=save).pack(side='right')
    ttk.Button(buttons, text='Cancel', command=dialog.destroy).pack(side='right', padx=6)
    dialog.bind('<Escape>', lambda event: dialog.destroy())
    dialog.grab_set()

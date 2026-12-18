"""Offline SDK manual, example descriptions and contextual hints."""
import platform
import sys
import tkinter as tk
from tkinter import messagebox, ttk

from cvmproject import ROOT, VERSION


def diagnostic_report(app):
    """Include only reproducibility metadata, never editor or console contents."""
    lines = ['CVM Studio ' + VERSION, 'OS ' + platform.system() + ' ' + platform.release(),
             'Architecture ' + platform.machine(), 'Python ' + sys.version.split()[0],
             'Tk ' + app.root.tk.call('info', 'patchlevel'),
             'Display %d x %d' % (app.root.winfo_screenwidth(), app.root.winfo_screenheight())]
    if app.session:
        plan = app.session.plan
        lines.extend(['Target ' + plan.options[1], 'Build ' + plan.build_type,
                      'Source diagnostics %d' % len(app.session.issues)])
    return '\n'.join(lines)


def copy_report(app):
    app.root.clipboard_clear()
    app.root.clipboard_append(diagnostic_report(app))
    app.status.set('Environment report copied. Review before sharing.')


def manuals():
    docs = ROOT / 'share/doc/cvm'
    return sorted((docs if docs.is_dir() else ROOT/'docs').glob('*.md'))


def manual(app, topic='studio'):
    paths = manuals()
    if not paths:
        messagebox.showerror('Help', 'SDK manuals are missing. Reinstall the SDK.')
        return
    win = tk.Toplevel(app.root)
    win.title('CVM Studio · Offline manuals')
    win.geometry('810x570')
    controls = ttk.Frame(win, padding=8)
    controls.pack(fill='x')
    names = [p.stem for p in paths]
    book = ttk.Combobox(controls, values=names, state='readonly')
    book.set(topic if topic in names else names[0])
    book.pack(side='left')
    query = ttk.Entry(controls)
    query.pack(side='left', fill='x', expand=True, padx=8)
    text = tk.Text(win, wrap='word', padx=18, pady=12, bg=app.theme['background'],
                   fg=app.theme['text'], font=app.mono)
    bar = ttk.Scrollbar(win, command=text.yview)
    text.configure(yscrollcommand=bar.set)
    bar.pack(side='right', fill='y')
    text.pack(fill='both', expand=True)
    text.tag_configure('heading', foreground=app.theme['accent'], spacing1=10, spacing3=5)
    text.tag_configure('hit', background=app.theme['accent'], foreground=app.theme['button_text'])

    def show(event=None):
        text.configure(state='normal')
        text.delete('1.0', 'end')
        try:
            data = paths[names.index(book.get())].read_text(encoding='utf-8')
        except OSError as error:
            data = str(error)
        for line in data.splitlines():
            text.insert('end', line + '\n', 'heading' if line.startswith('#') else '')
        text.mark_set('insert', '1.0')
        text.configure(state='disabled')

    def find(event=None):
        word = query.get()
        text.tag_remove('hit', '1.0', 'end')
        if word:
            pos = text.search(word, 'insert', nocase=True)
            if pos:
                end = pos + '+%dc' % len(word)
                text.tag_add('hit', pos, end)
                text.mark_set('insert', end)
                text.see(pos)
            else:
                win.bell()
    book.bind('<<ComboboxSelected>>', show)
    query.bind('<Return>', find)
    ttk.Button(controls, text='Find next', command=find).pack(side='right')
    show()
    query.focus_set()
    return win


def install(app, menu):
    help_menu = tk.Menu(menu, tearoff=False)
    menu.add_cascade(label='Help', menu=help_menu)
    for label, topic in [('Studio manual', 'studio'), ('Debugger', 'debugger'),
                         ('Simulator', 'simulation'), ('Compiler', 'compiler'),
                         ('Desktop C library', 'libc'), ('Floating point', 'floating-point'),
                         ('Fixed-point math', 'fixed')]:
        help_menu.add_command(label=label, command=lambda t=topic: manual(app, t))
    help_menu.add_command(label='Copy diagnostic report', command=lambda: copy_report(app))
    help_menu.add_command(label='About', command=lambda: messagebox.showinfo(
        'CVM Studio', 'CVM Studio %s\nANSI C compiler and VM\nPython %s · Tk %s' %
        (VERSION, sys.version.split()[0], app.root.tk.call('info', 'patchlevel'))))
    used = app.prefs['keys'].values()
    if 'F1' not in used:
        app.root.bind('<F1>', lambda event: manual(app, 'debugger' if app.ready else 'studio'))
    for name, button in app.buttons.items():
        hint = app.prefs['keys'].get(name)
        if hint:
            button.bind('<Enter>', lambda e, msg=name + '   ·   ' + hint: app.hint.set(msg))
            button.bind('<Leave>', lambda e: app.hint.set(''))

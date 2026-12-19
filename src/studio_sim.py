"""Simulator inputs and export of acknowledged changes as replay traces."""
from pathlib import Path
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk


class Instruments:
    def __init__(self, app, menu):
        self.app = app
        self.table = ttk.Treeview(app.logs, columns=('value', 'range'), height=5)
        self.table.heading('#0', text='I²C input')
        self.table.heading('value', text='Value')
        self.table.heading('range', text='Range')
        self.table.bind('<Double-1>', self.adjust)
        app.logs.add(self.table, text='Inputs')
        sim = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label='Simulator', menu=sim)
        from studio_commands import popup
        popup(self.table, sim)
        for label, cmd in [('Advance milliseconds…', 'advance'), ('GPIO input mask…', 'gpio'),
                           ('Inject event…', 'event')]:
            sim.add_command(label=label, command=lambda c=cmd: self.inject(c))
        for cmd in ('devices', 'events', 'history'):
            sim.add_command(label=cmd.capitalize(), command=lambda c=cmd: app.send(c))
        sim.add_command(label='Save input trace…', command=self.save)
        self.reset()

    def reset(self):
        self.rows = []
        self.time = 0
        self.table.delete(*self.table.get_children())

    def record(self, line):
        if line == 'restart':
            self.rows.clear()
        elif line.startswith(('control ', 'gpio ', 'event ')):
            self.rows.append('%d %s' % (self.time, (line[8:] if line.startswith('control ') else line)))

    def update(self, line):
        address, name, current, low, high, units = line.split(' ', 5)
        self.table.insert('', 'end', text=address + ' ' + name,
                          values=(current, '%s … %s %s' % (low, high, units)), tags=(low, high))

    def adjust(self, event):
        row = self.table.focus()
        if row and self.app.ready:
            low, high = map(int, self.table.item(row, 'tags'))
            name = self.table.item(row, 'text')
            value = simpledialog.askinteger('Device input', name, minvalue=low, maxvalue=high,
                                            initialvalue=self.table.set(row, 'value'))
            if value is not None:
                self.app.send('control %s %d' % (name, value))

    def inject(self, command):
        if not self.app.ready or self.app.session.plan.desktop:
            self.app.status.set('Pause a board simulator first')
            return
        prompt = {'advance': 'Milliseconds', 'event': 'Kind source value', 'gpio': 'GPIO mask'}
        args = simpledialog.askstring('Simulator', prompt[command])
        if args:
            self.app.send(command + ' ' + args.strip())

    def save(self):
        if not self.rows:
            self.app.status.set('No recorded inputs')
            return
        if len(self.rows) > 256:
            self.app.status.set('Trace exceeds the simulator limit of 256 changes')
            return
        path = filedialog.asksaveasfilename(initialdir=self.app.session.path.parent,
                                            defaultextension='.trace', initialfile='inputs.trace')
        if path:
            try:
                Path(path).write_text('\n'.join(self.rows) + '\n', encoding='utf-8')
            except OSError as error:
                messagebox.showerror('Trace export', str(error))

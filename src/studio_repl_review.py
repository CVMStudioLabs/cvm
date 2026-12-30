"""Edit a detached source list. Nothing here contacts the VM."""
import tkinter as tk
from tkinter import simpledialog, ttk, messagebox


class Review(simpledialog.Dialog):
    def __init__(self, parent, rows, title='Review and replay'):
        self.rows = list(rows)
        # Replay selection may change repeatedly before the user confirms.
        self.corrections = [reason if isinstance(reason, dict) else None
                            for _, reason in self.rows]
        self.index = None
        super().__init__(parent, title)

    def body(self, outer):
        """Scroll the review independently of the dialog action buttons."""
        self.minsize(360, 260)
        self.viewport = canvas = tk.Canvas(outer, highlightthickness=0)
        bar = ttk.Scrollbar(outer, command=canvas.yview)
        bar.pack(side='right', fill='y')
        canvas.configure(yscrollcommand=bar.set)
        canvas.pack(fill='both', expand=True)
        parent = ttk.Frame(canvas)
        self.populate(parent)
        parent.update_idletasks()
        window = canvas.create_window(0, 0, window=parent, anchor='nw')
        canvas.configure(width=parent.winfo_reqwidth(),
                         height=min(parent.winfo_reqheight(), self.winfo_screenheight() - 155))

        def fit(event):
            height = max(event.height, parent.winfo_reqheight())
            canvas.itemconfigure(window, width=event.width, height=height)
            canvas.configure(scrollregion=(0, 0, event.width, height))

        canvas.bind('<Configure>', fit)
        return self.editor

    def buttonbox(self):
        super().buttonbox()
        # simpledialog packs the body first. Give actions priority when shrinking.
        body, actions = self.pack_slaves()
        actions.pack_configure(side='bottom', before=body)

    def populate(self, parent):
        ttk.Label(parent, text='Only Run rows will execute. Edit a row below, then include it to retry.').pack()
        self.summary = tk.StringVar()
        ttk.Label(parent, textvariable=self.summary).pack(anchor='w')
        if any(reason == 'unsubmitted' for _, reason in self.rows):
            ttk.Label(parent, wraplength=490, text=(
                'Replay starts from the beginning. Unsubmitted rows never ran and stay inactive '
                'to prevent unexpected effects. Include remaining selects only those rows. '
                'Review dependencies before running.')).pack(anchor='w')
            self.include = ttk.Button(parent, text='Include remaining', command=self.include_remaining)
            self.include.pack(anchor='w')
        if any(isinstance(reason, dict) for _, reason in self.rows):
            self.error = tk.Text(parent, width=64, height=3, wrap='word')
            self.error.pack(fill='x')
            self.restore = ttk.Button(parent, text='Restore original', command=self.restore_original)
            self.restore.pack(anchor='w')
        self.listing = tk.Listbox(parent, exportselection=False, height=9)
        self.listing.pack(fill='both', expand=True)
        self.listing.bind('<<ListboxSelect>>', self.select)
        self.editor = tk.Text(parent, width=64, height=7, undo=True)
        self.editor.pack(fill='both', expand=True)
        ttk.Button(parent, text='Skip / Include', command=self.toggle).pack(side='left')
        ttk.Button(parent, text='Remove', command=self.remove).pack(side='left')
        self.refresh(next((i for i, (_, reason) in enumerate(self.rows) if reason), 0))

    def restore_original(self):
        reason = self.corrections[self.index]
        self.editor.delete('1.0', 'end')
        self.editor.insert('1.0', reason['original'])

    def store(self):
        if self.index is not None:
            self.rows[self.index] = self.editor.get('1.0', 'end-1c'), self.rows[self.index][1]

    def select(self, event):
        selected = self.listing.curselection()
        if selected:
            self.store()
            self.refresh(selected[0])

    def include_remaining(self):
        """Select the unexecuted tail without enabling failures or explicit skips."""
        self.store()
        self.rows = [(source, '' if reason == 'unsubmitted' else reason)
                     for source, reason in self.rows]
        self.refresh(self.index or 0)

    def refresh(self, index):
        active = sum(not reason for _, reason in self.rows)
        rejected = sum(reason == 'rejected' for _, reason in self.rows)
        pending = sum(reason == 'unsubmitted' for _, reason in self.rows)
        other = len(self.rows) - active - rejected - pending
        self.summary.set(f'{active} active · {rejected} rejected · {pending} unsubmitted · {other} other inactive')
        if hasattr(self, 'include'):
            self.include.configure(state='normal' if pending else 'disabled')
        self.listing.delete(0, 'end')
        self.editor.delete('1.0', 'end')
        self.index = None
        for i, (text, reason) in enumerate(self.rows):
            if isinstance(reason, dict):
                reason = 'correction draft'
            self.listing.insert('end', f"{i+1}  {reason or 'Run'}  {text.strip()[:60]}")
        if self.rows:
            self.index = min(index, len(self.rows)-1)
            self.listing.selection_set(self.index)
            self.listing.see(self.index)
            self.editor.insert('1.0', self.rows[self.index][0])
        if hasattr(self, 'error'):
            reason = self.corrections[self.index] if self.rows else None
            self.error.configure(state='normal')
            self.error.delete('1.0', 'end')
            if isinstance(reason, dict):
                self.error.insert('1.0', reason['diagnostic'])
            self.error.configure(state='disabled')
            self.restore.configure(state='normal' if isinstance(reason, dict) else 'disabled')
        self.editor.edit_reset()

    def toggle(self):
        if self.index is not None:
            self.store()
            text, reason = self.rows[self.index]
            self.rows[self.index] = text, '' if reason else (self.corrections[self.index] or 'skipped')
            self.refresh(self.index)

    def remove(self):
        if self.index is not None:
            self.rows.pop(self.index)
            self.corrections.pop(self.index)
            self.refresh(self.index)

    def validate(self):
        self.store()
        for i, (text, _) in enumerate(self.rows):
            if not text.strip() or text.lstrip().startswith(':') or '\0' in text:
                self.refresh(i)
                messagebox.showerror('Review', 'Enter source or remove this row.', parent=self)
                return False
        return True

    def apply(self):
        self.result = self.rows


class ProgramPreview(simpledialog.Dialog):
    """Generate source from a selection without mutating the session."""
    def __init__(self, parent):
        self.session = parent.session
        super().__init__(parent, 'Preview program')

    def body(self, parent):
        from tkinter.scrolledtext import ScrolledText
        ttk.Label(parent, text='Click to include or exclude. Keep dependencies and build before running.').pack()
        self.selected = tk.Listbox(parent, selectmode='multiple', height=6, exportselection=False)
        self.selected.pack(fill='x')
        self.indices = []
        for i, cell in enumerate(self.session.journal.cells, 1):
            cell = self.session.active_source(i)
            if cell is None:
                continue
            self.indices.append(i-1)
            self.selected.insert('end', f'{i}  {cell[:60]}')
        self.selected.selection_set(0, 'end')
        self.selected.bind('<<ListboxSelect>>', self.update_source)
        self.flat = tk.BooleanVar()
        for title, value in [('Keep submission helpers', False), ('Combine statements in main', True)]:
            ttk.Radiobutton(parent, text=title, variable=self.flat, value=value,
                            command=self.update_source).pack(anchor='w')
        self.source = ScrolledText(parent, height=12, width=66, wrap='none')
        self.source.pack(fill='both', expand=True)
        self.update_source()
        return self.selected

    def update_source(self, event=None):
        self.source.configure(state='normal')
        self.source.delete('1.0', 'end')
        self.source.insert('1.0', self.session.export(self.flat.get(), {self.indices[i] for i in self.selected.curselection()}))
        self.source.configure(state='disabled')

    def validate(self):
        if not self.selected.curselection():
            messagebox.showerror('Preview', 'Include at least one submission.', parent=self)
            return False
        return True

    def apply(self):
        self.update_source()
        self.result = self.source.get('1.0', 'end-1c')

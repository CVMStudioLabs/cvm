"""Edit a detached source list. Nothing here contacts the VM."""
import tkinter as tk
from tkinter import simpledialog, ttk, messagebox


class Review(simpledialog.Dialog):
    def __init__(self, parent, rows, title='Review and replay'):
        self.rows = list(rows)
        self.index = None
        super().__init__(parent, title)

    def body(self, parent):
        ttk.Label(parent, text='Only Run rows will execute. Edit a row below, then include it to retry.').pack()
        self.listing = tk.Listbox(parent, exportselection=False, height=9)
        self.listing.pack(fill='both', expand=True)
        self.listing.bind('<<ListboxSelect>>', self.select)
        self.editor = tk.Text(parent, width=64, height=7, undo=True)
        self.editor.pack(fill='both', expand=True)
        ttk.Button(parent, text='Skip / Include', command=self.toggle).pack(side='left')
        ttk.Button(parent, text='Remove', command=self.remove).pack(side='left')
        self.refresh(next((i for i, (_, reason) in enumerate(self.rows) if reason), 0))
        return self.editor

    def store(self):
        if self.index is not None:
            self.rows[self.index] = self.editor.get('1.0', 'end-1c'), self.rows[self.index][1]

    def select(self, event):
        selected = self.listing.curselection()
        if selected:
            self.store()
            self.refresh(selected[0])

    def refresh(self, index):
        self.listing.delete(0, 'end')
        self.editor.delete('1.0', 'end')
        self.index = None
        for i, (text, reason) in enumerate(self.rows):
            self.listing.insert('end', f"{i+1}  {reason or 'Run'}  {text.strip()[:60]}")
        if self.rows:
            self.index = min(index, len(self.rows)-1)
            self.listing.selection_set(self.index)
            self.listing.see(self.index)
            self.editor.insert('1.0', self.rows[self.index][0])
        self.editor.edit_reset()

    def toggle(self):
        if self.index is not None:
            self.store()
            text, reason = self.rows[self.index]
            self.rows[self.index] = text, '' if reason else 'skipped'
            self.refresh(self.index)

    def remove(self):
        if self.index is not None:
            self.rows.pop(self.index)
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

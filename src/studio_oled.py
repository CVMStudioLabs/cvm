"""Pixel-accurate monochrome preview shared by Studio display tools."""
import tkinter as tk
from tkinter import filedialog, messagebox, ttk


def photo(parent, data):
    """Decode 128 × 64 packed, row-major pixels, most significant bit first."""
    if len(data) != 1024:
        raise ValueError('Expected 1024 display bytes')
    return tk.PhotoImage(master=parent, data=b'P5\n128 64\n255\n' + bytes(
        255 if byte & (128 >> i) else 0 for byte in data for i in range(8)), format='PPM')


class Display:
    """Keep the native frame independent of the optional enlarged window."""

    def __init__(self, root):
        self.root = root
        self.window = self.image = None
        self.zoom = tk.StringVar(root, '4')
        self.caption = tk.StringVar(root)
        self.address = 'SSD1306'

    def update(self, data):
        self.image = photo(self.root, data) if data else None
        if self.window:
            self.window.title(self.address + " · CVM Studio")
        state = 'No frame' if not data else 'Blank' if not any(data) else 'Frame'
        self.caption.set(f'{self.address} · 128 × 64 · {state}')
        self.draw()

    def open(self):
        if self.window:
            self.window.deiconify()
            self.window.lift()
            return
        win = self.window = tk.Toplevel(self.root)
        win.title(self.address + ' · CVM Studio')
        win.protocol('WM_DELETE_WINDOW', self.close)
        win.bind('<Escape>', lambda e: self.close())
        bar = ttk.Frame(win, padding=6)
        bar.pack(fill='x')
        ttk.Label(bar, textvariable=self.caption).pack(side='left')
        self.export = ttk.Button(bar, text='Save PNG…', command=self.save)
        self.export.pack(side='right')
        scale = ttk.Combobox(bar, state='readonly', width=3, values=tuple(range(1, 9)),
                             textvariable=self.zoom)
        scale.pack(side='right', padx=5)
        scale.bind('<<ComboboxSelected>>', lambda e: self.draw())
        ttk.Label(bar, text='Zoom ×').pack(side='right')
        self.view = tk.Canvas(win, bg='#20242a', width=512, height=256, highlightthickness=0)
        x = ttk.Scrollbar(win, orient='horizontal', command=self.view.xview)
        y = ttk.Scrollbar(win, command=self.view.yview)
        self.view.configure(xscrollcommand=x.set, yscrollcommand=y.set)
        x.pack(side='bottom', fill='x')
        y.pack(side='right', fill='y')
        self.view.pack(fill='both', expand=True)
        self.draw()

    def draw(self):
        if not self.window:
            return
        panel = self.view
        panel.delete('all')
        self.export.configure(state='normal' if self.image else 'disabled')
        if self.image:
            self.scaled = self.image.zoom(int(self.zoom.get()))
            panel.create_image(0, 0, anchor='nw', image=self.scaled)
        else:
            panel.create_text(20, 20, anchor='nw', fill='white', text='No frame')
        panel.configure(scrollregion=panel.bbox('all'))

    def save(self):
        # A file dialog can process another simulator update.
        frame = self.image
        if not frame:
            return
        path = filedialog.asksaveasfilename(parent=self.window, defaultextension='.png',
                                            filetypes=[('PNG image', '*.png')])
        if path:
            try:
                frame.write(path, format='png')
            except tk.TclError as error:
                messagebox.showerror('Save PNG', str(error), parent=self.window)

    def close(self):
        if self.window:
            self.window.destroy()
            self.window = self.scaled = None


def unpack_pages(data):
    """Convert eight vertical SSD1306 pages into horizontal packed rows."""
    if len(data) != 1024:
        raise ValueError('Expected 8 pages of 128 bytes')
    rows = bytearray(1024)
    for offset, column in enumerate(data):
        page, x = divmod(offset, 128)
        for bit in range(8):
            if column & (1 << bit):
                rows[page * 128 + bit * 16 + x // 8] |= 128 >> (x % 8)
    return bytes(rows)

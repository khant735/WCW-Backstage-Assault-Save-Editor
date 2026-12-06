"""Read-only metadata inspector for generic PS1 main RAM snapshots."""
import tkinter as tk
from tkinter import ttk, filedialog
from pathlib import Path
from psx_gpu_diagnostics import scan_packets, summarize_links, direct_links


def open_gpu_inspector(parent):
    win = tk.Toplevel(parent)
    win.title('PS1 RAM texture diagnostics')
    status = tk.StringVar(value='Open a raw little-endian main RAM snapshot (not VRAM).')
    tk.Label(win, textvariable=status, wraplength=680).pack(fill='x')
    frame = ttk.Frame(win)
    frame.pack(fill='both', expand=True)
    columns = ('page', 'origin', 'clut', 'palette', 'links')
    tree = ttk.Treeview(frame, columns=columns, show='headings', height=15)
    scroll = ttk.Scrollbar(frame, orient='vertical', command=tree.yview)
    tree.configure(yscrollcommand=scroll.set)
    for col, title, width in zip(columns,
            ('TPAGE', 'VRAM origin (words)', 'CLUT', 'CLUT origin', 'Direct links'),
            (85, 155, 85, 130, 90)):
        tree.heading(col, text=title)
        tree.column(col, width=width, minwidth=60)
    tree.pack(side='left', fill='both', expand=True)
    scroll.pack(side='right', fill='y')

    def load():
        path = filedialog.askopenfilename(parent=win, filetypes=[('Raw RAM', '*.bin'), ('All files', '*')])
        if not path:
            return
        try:
            with open(path, 'rb') as f:
                raw = f.read(0x200001)
            if len(raw) != 0x200000:
                raise ValueError('Expected exactly 2 MiB of PS1 main RAM.')
            packets = scan_packets(raw)
            rows = summarize_links(packets)
        except (OSError, ValueError) as exc:
            status.set(str(exc))
            return
        tree.delete(*tree.get_children())
        for (page, clut), count in rows:
            tree.insert('', 'end', values=(f'0x{page:03X}',
                f'{(page&15)*64}, {((page>>4)&1)*256}', f'0x{clut:04X}',
                f'{(clut&63)*16}, {(clut>>6)&511}', count))
        status.set(f'{Path(path).name}: {len(packets)} candidates; '
                   f'{len(direct_links(packets))} direct links. Not proof of GPU submission.')
    ttk.Button(win, text='Open RAM dump', command=load).pack(pady=5)
    return win

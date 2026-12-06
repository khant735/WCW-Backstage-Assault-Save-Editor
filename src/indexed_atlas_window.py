"""Standalone atlas tool for user-created indexed PNG textures."""
import json
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
from pathlib import Path
from PIL import Image, ImageTk
from indexed_atlas import read_indexed_png, build_atlas, atlas_metadata, remap_obj


def open_indexed_atlas(parent, open_preview=None):
    win = tk.Toplevel(parent)
    win.title('Indexed PNG atlas builder')
    status = tk.StringVar(value='Choose user-created indexed PNG textures.')
    size = tk.StringVar(value='256')
    ttk.Label(win, textvariable=status, wraplength=650).pack(fill='x')
    toolbar = ttk.Frame(win)
    toolbar.pack(fill='x')
    ttk.Label(toolbar, text='Atlas size').pack(side='left')
    ttk.Combobox(toolbar, textvariable=size, values=('128','256','512','1024','2048'),
                 state='readonly', width=6).pack(side='left')
    preview = ttk.Label(win)
    preview.pack()
    regions = tk.Listbox(win, height=8, width=65)
    regions.pack(fill='both', expand=True)
    current = None

    def load():
        nonlocal current
        paths = filedialog.askopenfilenames(parent=win, filetypes=[('Indexed PNG','*.png')])
        if not paths:
            return
        try:
            n = int(size.get())
            candidate = build_atlas((read_indexed_png(p) for p in paths), n, n)
            im = candidate.image.resize((min(512,n*2),)*2, Image.Resampling.NEAREST)
            photo = ImageTk.PhotoImage(im)
            preview.configure(image=photo)
            preview.image = photo
            regions.delete(0, 'end')
            for name, r in candidate.regions.items():
                regions.insert('end', f'{name}: {r.x}, {r.y} — {r.width} × {r.height}')
            current = candidate
            status.set(f'{n} × {n} atlas, {len(current.regions)} regions')
            save.configure(state='normal')
            model.configure(state='normal')
        except (OSError, ValueError) as exc:
            messagebox.showerror('Atlas builder', str(exc), parent=win)

    def export():
        if current is None:
            return
        name = filedialog.asksaveasfilename(parent=win, defaultextension='.png',
                                           initialfile='atlas.png', filetypes=[('PNG','*.png')])
        if not name:
            return
        path = Path(name)
        meta = path.with_suffix('.json')
        if meta.exists() and not messagebox.askyesno('Replace metadata', f'Replace {meta.name}?', parent=win):
            return
        try:
            current.image.save(path)
            meta.write_text(json.dumps(atlas_metadata(current), indent=2), encoding='utf-8')
            status.set(f'Saved {path.name} and {meta.name}')
        except OSError as exc:
            messagebox.showerror('Atlas export', str(exc), parent=win)

    def export_model():
        if current is None:
            return
        name = filedialog.askopenfilename(parent=win, filetypes=[('User-authored OBJ','*.obj')])
        if not name:
            return
        folder = filedialog.askdirectory(parent=win, title='Choose destination for new preview package')
        if not folder:
            return
        try:
            import tempfile
            text = remap_obj(Path(name).read_text(encoding='utf-8'), current)
            root = Path(tempfile.mkdtemp(prefix='atlas-model-', dir=folder))
            current.image.save(root/'atlas.png')
            (root/'atlas.mtl').write_text('newmtl atlas\nKd 1 1 1\nmap_Kd atlas.png\n', encoding='ascii')
            target = root/'model.obj'
            target.write_text(text, encoding='utf-8')
            status.set(f'Saved {root.name}')
            if open_preview:
                open_preview(win, str(target))
        except (OSError, ValueError) as exc:
            messagebox.showerror('Model atlas', str(exc), parent=win)

    ttk.Button(toolbar, text='Choose PNG textures', command=load).pack(side='left')
    save = ttk.Button(toolbar, text='Export PNG + JSON', command=export, state='disabled')
    save.pack(side='left')
    model = ttk.Button(win, text='Pack user OBJ + open 3D Preview', command=export_model, state='disabled')
    model.pack()
    return win

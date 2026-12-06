"""Display-only texture zoom and pan; never resample the exported source."""
import math
import tkinter as tk
from tkinter import ttk

from PIL import Image, ImageDraw, ImageTk

MAX_ZOOM = 16.0
FILTERS = {
    'Nearest': Image.Resampling.NEAREST,
    'Bilinear': Image.Resampling.BILINEAR,
    'Bicubic': Image.Resampling.BICUBIC,
}


def fit_zoom(image_size, viewport):
    """Fit inside the viewport, including enlargement of small PS1 textures."""
    w, h = image_size
    vw, vh = viewport
    return min(MAX_ZOOM, max(1, vw) / w, max(1, vh) / h)


def clamp_origin(image_size, viewport, zoom, origin):
    """Center an image on axes that fit; constrain panning on larger axes."""
    result = []
    for size, visible, pos in zip(image_size, viewport, origin):
        extent = max(1, round(size * zoom))
        result.append((visible - extent) / 2 if extent <= visible
                      else min(0, max(visible - extent, pos)))
    return tuple(result)


def zoom_origin(origin, old_zoom, new_zoom, anchor):
    """Keep the texture coordinate under the cursor fixed during zoom."""
    return tuple(a - (a - p) * new_zoom / old_zoom for p, a in zip(origin, anchor))


def render_visible(image, viewport, zoom, origin, resample):
    """Render only the visible image rectangle, even at 16x on a 4K screen.

    Returns a checkerboard-composited RGB tile and its canvas coordinates.
    """
    vw, vh = viewport
    x, y = map(round, origin)
    w, h = (max(1, round(n * zoom)) for n in image.size)
    left, top = max(0, x), max(0, y)
    right, bottom = min(vw, x + w), min(vh, y + h)
    if right <= left or bottom <= top:
        return None, (left, top)
    tw, th = right - left, bottom - top
    sx, sy = image.width / w, image.height / h
    tile = image.transform(
        (tw, th), Image.Transform.AFFINE,
        (sx, 0, (left - x) * sx, 0, sy, (top - y) * sy),
        resample=resample,
    ).convert('RGBA')
    checker = Image.new('RGB', (tw, th), '#b9b9b9')
    draw = ImageDraw.Draw(checker)
    step = 12
    # Anchor the checkerboard to the displayed image, not the visible crop.
    ox, oy = left - x, top - y
    for yy in range(-(oy % step), th, step):
        for xx in range(-(ox % step), tw, step):
            if ((xx + ox) // step + (yy + oy) // step) % 2:
                draw.rectangle((xx, yy, xx + step - 1, yy + step - 1), fill='#e0e0e0')
    checker.paste(tile, mask=tile.getchannel('A'))
    return checker, (left, top)


def configure_preview_window(win):
    """Keep the main editor fixed-size, but let this tool resize freely."""
    sw, sh = win.winfo_screenwidth(), win.winfo_screenheight()
    scale = max(.5, float(win.tk.call('tk', 'scaling')) * 72 / 96)
    w = min(round(1120 * scale), max(1, sw - round(48 * scale)))
    h = min(round(650 * scale), max(1, sh - round(96 * scale)))
    win.geometry(f'{w}x{h}+{max(0,(sw-w)//2)}+{max(0,(sh-h)//2)}')
    win.minsize(min(w, round(640 * scale)), min(h, round(420 * scale)))
    win.resizable(True, True)


class PreviewPane(tk.Frame):
    def __init__(self, parent, viewer, title):
        super().__init__(parent)
        self.viewer = viewer
        self.image = None
        self.zoom = 1.0
        self.origin = (0, 0)
        self.pending = None
        self.photo = None
        self.drag = None
        self.title = title
        self.info = tk.StringVar(value=title)
        ttk.Label(self, textvariable=self.info, anchor='center').pack(fill='x')
        self.canvas = tk.Canvas(self, background='#252525', highlightthickness=0,
                                width=1, height=1, cursor='fleur')
        self.canvas.pack(fill='both', expand=True)
        self.item = self.canvas.create_image(0, 0, anchor='nw')
        self.canvas.bind('<Configure>', self.schedule)
        self.canvas.bind('<Map>', self.schedule)
        self.canvas.bind('<MouseWheel>', self.wheel)
        self.canvas.bind('<Button-4>', self.wheel)
        self.canvas.bind('<Button-5>', self.wheel)
        self.canvas.bind('<ButtonPress-1>', self.start_drag)
        self.canvas.bind('<B1-Motion>', self.pan)
        self.canvas.bind('<ButtonRelease-1>', self.stop_drag)
        self.canvas.bind('<Double-Button-1>', self.fullscreen)
        self.bind('<Destroy>', self.cleanup, add='+')

    def viewport(self):
        return max(1, self.canvas.winfo_width()), max(1, self.canvas.winfo_height())

    def set_image(self, image):
        if self.image is None or self.image.size != image.size:
            self.origin = (0, 0)
        self.image = image
        self.schedule()

    def clear_image(self):
        self.image = None
        self.canvas.itemconfigure(self.item, image='')
        self.photo = None
        self.info.set(self.title)

    def schedule(self, event=None):
        if self.pending is None:
            self.pending = self.after_idle(self.redraw)

    def cleanup(self, event):
        if event.widget is self and self.pending is not None:
            self.after_cancel(self.pending)
            self.pending = None

    def redraw(self):
        self.pending = None
        if self.image is None or not self.winfo_ismapped():
            return
        viewport = self.viewport()
        self.zoom = fit_zoom(self.image.size, viewport) if self.viewer.fit else self.viewer.zoom
        self.origin = clamp_origin(self.image.size, viewport, self.zoom, self.origin)
        tile, pos = render_visible(self.image, viewport, self.zoom, self.origin,
                                   FILTERS[self.viewer.filter.get()])
        if tile is not None:
            self.photo = ImageTk.PhotoImage(tile, master=self.canvas)
            self.canvas.coords(self.item, *pos)
            self.canvas.itemconfigure(self.item, image=self.photo)
        self.info.set(f'{self.title} | {self.image.width} × {self.image.height} px | {self.zoom:.2f}×')

    def wheel(self, event):
        steps = (1 if event.num == 4 else -1 if event.num == 5 else
                 math.copysign(max(1, abs(event.delta) / 120), event.delta) if event.delta else 0)
        if steps:
            self.viewer.set_zoom(self.zoom * 1.25 ** steps, self, (event.x, event.y))
        return 'break'

    def start_drag(self, event):
        self.drag = (event.x, event.y)

    def stop_drag(self, event):
        self.drag = None

    def pan(self, event):
        if self.drag is not None and self.image is not None and not self.viewer.fit:
            dx, dy = event.x - self.drag[0], event.y - self.drag[1]
            self.origin = clamp_origin(self.image.size, self.viewport(), self.zoom,
                                       (self.origin[0] + dx, self.origin[1] + dy))
            self.drag = (event.x, event.y)
            self.schedule()
        return 'break'

    def fullscreen(self, event):
        self.drag = None
        self.viewer.toggle_fullscreen()
        return 'break'


class ImagePreview(tk.Frame):
    """One or more image panes with shared zoom/filter controls."""
    def __init__(self, parent, titles=('Image',)):
        super().__init__(parent)
        self.win = parent.winfo_toplevel()
        self.fit = True
        self.zoom = 1.0
        self.filter = tk.StringVar(value='Nearest')
        self.zoom_var = tk.DoubleVar(value=1)
        self.mode = tk.StringVar(value='Both' if len(titles) > 1 else titles[0])
        self.status = tk.StringVar(value='Fit to window')
        self.fullscreen = False
        self.syncing = False
        bar = ttk.Frame(self)
        bar.pack(fill='x', padx=4, pady=3)
        ttk.Button(bar, text='Fit', width=4, command=self.fit_window).pack(side='left')
        ttk.Button(bar, text='1×', width=4, command=lambda: self.set_zoom(1)).pack(side='left')
        ttk.Button(bar, text='−', width=3, command=lambda: self.step(-.25)).pack(side='left')
        ttk.Button(bar, text='+', width=3, command=lambda: self.step(.25)).pack(side='left')
        ttk.Scale(bar, from_=1, to=MAX_ZOOM, variable=self.zoom_var,
                  command=self.slider).pack(side='left', fill='x', expand=True, padx=5)
        ttk.Label(bar, textvariable=self.status, width=13).pack(side='left')
        ttk.Button(bar, text='Fullscreen', command=self.toggle_fullscreen).pack(side='right')
        options = ttk.Frame(self)
        options.pack(fill='x', padx=4, pady=(0, 3))
        ttk.Label(options, text='Filter:').pack(side='left')
        combo = ttk.Combobox(options, textvariable=self.filter, values=list(FILTERS),
                             state='readonly', width=10)
        combo.pack(side='left', padx=4)
        combo.bind('<<ComboboxSelected>>', lambda event: self.redraw())
        if len(titles) > 1:
            for name in ('Both', *titles):
                ttk.Radiobutton(options, text=name, value=name, variable=self.mode,
                                command=self.layout).pack(side='left', padx=3)
        ttk.Label(self, text='Wheel: zoom | Drag: pan | Double-click / F11: fullscreen | Esc: exit').pack(fill='x')
        self.area = ttk.Frame(self)
        self.area.pack(fill='both', expand=True)
        self.panes = [PreviewPane(self.area, self, title) for title in titles]
        self.layout()
        self.win.bind('<F11>', self.toggle_fullscreen, add='+')
        self.win.bind('<Escape>', self.exit_fullscreen, add='+')

    def layout(self):
        for i, pane in enumerate(self.panes):
            pane.grid_forget()
            self.area.columnconfigure(i, weight=0, uniform='')
        self.area.rowconfigure(0, weight=1)
        visible = [p for p in self.panes if self.mode.get() in ('Both', p.title)]
        for i, pane in enumerate(visible):
            self.area.columnconfigure(i, weight=1, uniform='image')
            pane.grid(row=0, column=i, sticky='nsew', padx=2)
        self.redraw()

    def redraw(self):
        for pane in self.panes:
            pane.schedule()

    def fit_window(self):
        self.fit = True
        self.status.set('Fit to window')
        self.redraw()

    def set_zoom(self, zoom, active=None, anchor=None):
        zoom = min(MAX_ZOOM, max(1.0, float(zoom)))
        for pane in self.panes:
            point = anchor if pane is active else tuple(v / 2 for v in pane.viewport())
            pane.origin = zoom_origin(pane.origin, pane.zoom, zoom, point)
            pane.zoom = zoom
        self.fit = False
        self.zoom = zoom
        self.syncing = True
        self.zoom_var.set(zoom)
        self.syncing = False
        self.status.set(f'{zoom:.2f}× / {zoom*100:.0f}%')
        self.redraw()

    def slider(self, value):
        if not self.syncing:
            self.set_zoom(round(float(value), 2))

    def step(self, delta):
        pane = next((p for p in self.panes if p.winfo_ismapped()), self.panes[0])
        self.set_zoom(pane.zoom + delta)

    def toggle_fullscreen(self, event=None):
        self.fullscreen = not self.fullscreen
        self.win.attributes('-fullscreen', self.fullscreen)
        return 'break'

    def exit_fullscreen(self, event=None):
        if self.fullscreen:
            self.toggle_fullscreen()
            return 'break'

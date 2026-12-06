import sys
import tkinter as tk
import unittest
from pathlib import Path
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'src'))
from image_preview import (ImagePreview, FILTERS, fit_zoom, clamp_origin,
                           zoom_origin, render_visible)


class ImagePreviewTests(unittest.TestCase):
    def test_fit_enlarges_portraits_and_shrinks_large_images(self):
        self.assertAlmostEqual(fit_zoom((229, 147), (800, 600)), 800 / 229)
        self.assertEqual(fit_zoom((1600, 800), (800, 600)), .5)
        self.assertEqual(fit_zoom((1, 1), (3840, 2160)), 16)

    def test_center_and_pan_bounds(self):
        self.assertEqual(clamp_origin((100, 50), (400, 400), 2, (-10, -30)), (100, 150))
        self.assertEqual(clamp_origin((100, 50), (400, 400), 8, (-1000, 10)), (-400, 0))
        self.assertEqual(clamp_origin((100, 50), (400, 400), 8, (-25, 0)), (-25, 0))

    def test_cursor_anchor(self):
        point = (100, 90)
        old = (-20, -30)
        new = zoom_origin(old, 2, 4, point)
        self.assertEqual(new, (-140, -150))
        self.assertEqual(zoom_origin(new, 4, 2, point), old)

    def test_native_and_nearest_preserve_pixel_values(self):
        im = Image.new('RGBA', (2, 1))
        im.putdata([(255, 0, 0, 255), (0, 255, 0, 255)])
        native, xy = render_visible(im, (100, 100), 1, (49, 50), FILTERS['Nearest'])
        self.assertEqual(xy, (49, 50))
        self.assertEqual(native.tobytes(), im.convert('RGB').tobytes())
        scaled, _ = render_visible(im, (8, 4), 4, (0, 0), FILTERS['Nearest'])
        self.assertEqual(scaled.getpixel((3, 0)), (255, 0, 0))
        self.assertEqual(scaled.getpixel((4, 0)), (0, 255, 0))
        for name in ('Bilinear', 'Bicubic'):
            filtered, _ = render_visible(im, (8, 4), 4, (0, 0), FILTERS[name])
            self.assertNotEqual(filtered.getpixel((3, 0)), (255, 0, 0))

    def test_4k_zoom_renders_only_visible_part_without_mutating_source(self):
        im = Image.new('RGBA', (1024, 1024), (20, 40, 60, 255))
        before = im.tobytes()
        for resampling in FILTERS.values():
            rendered, pos = render_visible(im, (3840, 2160), 16, (-9600, -8000), resampling)
            self.assertEqual(rendered.size, (3840, 2160))
            self.assertEqual(pos, (0, 0))
            self.assertEqual(rendered.getpixel((0, 0)), (20, 40, 60))
        self.assertEqual(im.tobytes(), before)

    def test_transparency_checkerboard_stays_anchored_during_pan(self):
        im = Image.new('RGBA', (8, 8), (255, 0, 0, 0))
        entire, _ = render_visible(im, (32, 32), 4, (0, 0), FILTERS['Nearest'])
        cropped, _ = render_visible(im, (20, 20), 4, (-7, -9), FILTERS['Nearest'])
        self.assertEqual(cropped.tobytes(), entire.crop((7, 9, 27, 29)).tobytes())
        self.assertNotEqual(entire.getpixel((0, 0)), entire.getpixel((12, 0)))
        self.assertEqual(im.getpixel((0, 0)), (255, 0, 0, 0))

    def test_tk_viewer_smoke(self):
        try:
            root = tk.Tk()
        except tk.TclError:
            self.skipTest('No graphical display available')
        try:
            root.geometry('900x600')
            view = ImagePreview(root, ('Original', 'Adjusted'))
            view.pack(fill='both', expand=True)
            for pane in view.panes:
                pane.set_image(Image.new('RGBA', (32, 32), 'red'))
            root.update()
            self.assertIsNotNone(view.panes[0].photo)
            self.assertGreater(view.panes[0].zoom, 1)
            view.set_zoom(16)
            root.update()
            self.assertEqual(view.panes[0].zoom, 16)
            view.mode.set('Adjusted')
            view.layout()
            view.fit_window()
            root.update()
            self.assertFalse(view.panes[0].winfo_ismapped())
            self.assertTrue(view.panes[1].winfo_ismapped())
            self.assertGreater(view.panes[1].zoom, 1)
        finally:
            root.destroy()

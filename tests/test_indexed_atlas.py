import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'src'))
from indexed_atlas import IndexedTexture, Region, build_atlas


class IndexedAtlasTests(unittest.TestCase):
    def test_palettes_and_uv(self):
        a = IndexedTexture('a', 2, 1, b'\x00\x01', ((0,0,0,0),(255,0,0,255)))
        b = IndexedTexture('b', 2, 1, b'\x00\x01', ((0,0,0,0),(0,255,0,255)))
        atlas = build_atlas([a,b], 4, 2)
        self.assertEqual(atlas.image.getpixel((1,0)), (255,0,0,255))
        self.assertEqual(atlas.image.getpixel((3,0)), (0,255,0,255))
        self.assertEqual(atlas.uv('b',1,0), (3.5/4, 1-.5/2))
        self.assertEqual(atlas.image.getpixel((2,0)), (0,0,0,0))
        with self.assertRaises(ValueError):
            atlas.uv('b',2,0)

    def test_new_row_and_overflow(self):
        a = IndexedTexture('a', 3, 2, bytes(6), ((1,2,3,255),))
        b = IndexedTexture('b', 2, 1, bytes(2), ((4,5,6,255),))
        self.assertEqual(build_atlas([a,b],4,3).regions['b'], Region(0,2,2,1))
        with self.assertRaises(ValueError):
            build_atlas([a,b],4,2)

    def test_invalid_inputs(self):
        a = IndexedTexture('a',1,1,b'\x01', ((0,0,0,0),))
        with self.assertRaises(ValueError):
            build_atlas([a])
        b = IndexedTexture('b',1,1,b'\x00', ((0,0,0,0),))
        with self.assertRaises(ValueError):
            build_atlas([b,b])
        with self.assertRaises(ValueError):
            build_atlas([])

    def test_png_input_and_metadata(self):
        from PIL import Image
        from tempfile import TemporaryDirectory
        from indexed_atlas import read_indexed_png, atlas_metadata
        with TemporaryDirectory() as directory:
            p = Path(directory) / 'test.png'
            im = Image.new('P', (2,1))
            im.putpalette([0,0,0, 255,0,0] + [0]*762)
            im.putdata([0,1])
            im.save(p, transparency=0)
            atlas = build_atlas([read_indexed_png(p)])
            self.assertEqual(atlas.image.getpixel((0,0)), (0,0,0,0))
            self.assertEqual(atlas.image.getpixel((1,0)), (255,0,0,255))
            self.assertEqual(atlas_metadata(atlas)['regions']['test.png']['width'], 2)

    def test_remap_user_obj(self):
        from indexed_atlas import remap_obj
        a = IndexedTexture('a.png', 2, 2, bytes(4), ((255,0,0,255),))
        b = IndexedTexture('b.png', 2, 2, bytes(4), ((0,255,0,255),))
        atlas = build_atlas([a,b], 4, 2)
        obj = 'v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nusemtl b.png\nf 1/1 2/2 3/3\n'
        result = remap_obj(obj, atlas)
        self.assertIn('vt 0.625 0.25', result)
        self.assertIn('vt 0.875 0.25', result)
        self.assertIn('f 1/1 2/2 3/3', result)
        with self.assertRaises(ValueError):
            remap_obj(obj.replace('b.png','missing.png'), atlas)

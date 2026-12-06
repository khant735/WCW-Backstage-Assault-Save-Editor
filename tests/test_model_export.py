import sys
import tempfile
import unittest
from pathlib import Path
from PIL import Image
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'src'))
from model_export import export_preview_package, roster_model_path


class ModelExportTests(unittest.TestCase):
    def setUp(self):
        self.vertices=[(10,20,30),(11,20,30),(10,21,30)]
        self.faces=[[0,1,2]]
        self.groups=['body']
        self.uv=[(0,0),(1,0),(0,1)]
        self.red=Image.new('RGBA',(2,2),(255,0,0,255))

    def test_single_atlas_original_coordinates_and_unique_output(self):
        with tempfile.TemporaryDirectory() as folder:
            arguments=(folder,self.vertices,self.faces,self.groups,self.uv,[([0,1,2],'red')],{'red':self.red})
            root=export_preview_package(*arguments)
            obj=(root/'wrestler.obj').read_text()
            self.assertIn('v 10 20 30',obj)
            self.assertIn('f 1/1 2/2 3/3',obj)
            self.assertIn('map_Kd atlas.png',(root/'wrestler.mtl').read_text())
            with Image.open(root/'atlas.png') as image:
                self.assertEqual(image.size,(2,2))
                self.assertEqual(image.getpixel((0,0)),(255,0,0,255))
            self.assertNotEqual(root,export_preview_package(*arguments))

    def test_multi_atlas_remaps_uv_and_rejects_repeating_uv(self):
        blue=Image.new('RGBA',(1,3),(0,0,255,255))
        with tempfile.TemporaryDirectory() as folder:
            args=(folder,self.vertices,self.faces*2,self.groups*2,self.uv,[([0,1,2],'red'),([0,1,2],'blue')],{'red':self.red,'blue':blue})
            root=export_preview_package(*args)
            with Image.open(root/'atlas.png') as image:
                self.assertEqual(image.size,(7,5))
                self.assertEqual(image.getpixel((1,1)),(255,0,0,255))
                self.assertEqual(image.getpixel((5,1)),(0,0,255,255))
            values=[tuple(map(float,l.split()[1:])) for l in (root/'wrestler.obj').read_text().splitlines() if l.startswith('vt ')]
            self.assertAlmostEqual(values[0][0],1/7)
            self.assertAlmostEqual(values[3][0],5/7)
            self.uv[0]=(-1,0)
            with self.assertRaisesRegex(ValueError,'repeating UVs'):
                export_preview_package(*args)
            self.assertEqual(len(list(Path(folder).iterdir())),1)

    def test_roster_path(self):
        with tempfile.TemporaryDirectory() as folder:
            expected=Path(folder)/'costu303'/'wrestler.obj'
            self.assertEqual(roster_model_path(folder,30,3),expected)
            expected.parent.mkdir()
            alternate=expected.with_name('body.obj')
            alternate.touch()
            self.assertEqual(roster_model_path(folder,30,3),alternate)
            with self.assertRaises(ValueError):roster_model_path(folder,30,4)

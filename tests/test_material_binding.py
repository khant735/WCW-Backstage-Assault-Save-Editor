import sys
import unittest
from pathlib import Path
from PIL import Image
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'src'))
from material_binding import MaterialAtlas


class MaterialBindingTests(unittest.TestCase):
    def test_placement_and_bounds(self):
        atlas=MaterialAtlas()
        red=Image.new('RGBA',(2,3),(255,0,0,255))
        atlas.place(red,10,20,'test')
        self.assertEqual(atlas.image.getpixel((10,20)),(255,0,0,255))
        self.assertEqual(atlas.image.getpixel((9,20)),(0,0,0,0))
        with self.assertRaises(ValueError):atlas.place(red,11,21,'overlap')
        with self.assertRaises(ValueError):atlas.place(red,255,0,'outside')
        self.assertEqual(len(atlas.regions),1)
        atlas.clear()
        self.assertEqual(atlas.image.getpixel((10,20)),(0,0,0,0))
        self.assertFalse(atlas.regions)

    def test_candidate_uv_and_atlas_material(self):
        import struct
        import tempfile
        import WCWSaveEditor as e
        raw=bytearray(160)
        struct.pack_into('<5H',raw,0,0x7130,1,1,0,3)
        struct.pack_into('<II',raw,0x18,96,104)
        struct.pack_into('<III',raw,0x38,3,72,0)
        for i,v in enumerate(((0,0,0),(1,0,0),(0,1,0))):
            struct.pack_into('<3h',raw,72+8*i,*v)
        struct.pack_into('<4H',raw,96,0,4,8,0)
        for i,(u,v) in enumerate(((10,20),(11,20),(10,21))):
            struct.pack_into('<BBH',raw,104+4+12*i+8,u,v,0xb8)
        with tempfile.TemporaryDirectory() as folder:
            target=Path(folder)/'body.obj'
            self.assertEqual(e.export_native_v3o_candidate(raw,target,atlas=True),(3,1))
            text=target.read_text()
            self.assertIn('mtllib body.mtl',text)
            self.assertIn('usemtl reference_atlas',text)
            self.assertIn(f'vt {10.5/256} {1-20.5/256}',text)

    def test_saved_profile_exact_resource_validation(self):
        from material_binding import binding_profile, restore_profile
        from roster_resources import Resource
        model=Resource('model.v3o',b'model')
        texture=Resource('costume/texture.pup',b'texture')
        image=Image.new('RGBA',(2,3),(25,50,75,255))
        atlas=MaterialAtlas()
        atlas.place(image,17,21,texture.path)
        profile=binding_profile(model,[texture],atlas)
        selected,restored=restore_profile(profile,[model],[texture],lambda _:image)
        self.assertEqual(selected,model)
        self.assertEqual(restored.image.tobytes(),atlas.image.tobytes())
        with self.assertRaisesRegex(ValueError,'changed resource'):
            restore_profile(profile,[model],[Resource(texture.path,b'wrong')],lambda _:image)
        with self.assertRaisesRegex(ValueError,'dimensions changed'):
            restore_profile(profile,[model],[texture],lambda _:Image.new('RGBA',(3,3)))

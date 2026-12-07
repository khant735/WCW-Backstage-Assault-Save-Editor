import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'src'))
import WCWSaveEditor as e
from roster_resources import RosterResources
from test_disc_index import big


class NativeResourcesTests(unittest.TestCase):
    def test_costume_resolution_and_duplicates(self):
        expected_preset = bytes([7])*5 + bytes(1) + bytes([7])*240
        class Disc:
            entries={'COSTUMES.BIG':None,'CAW_DATA.BIG':None,'MOD3D.BIG':None}
            def read(self, name):
                return {
                    'COSTUMES.BIG':big([(b'costu303.big',big([(b'head.pup',b'a'),(b'head.pup',b'b')]))]),
                    'CAW_DATA.BIG':big([(b'cawbin.big',big([(b'cawcobin.big',big([(b'cawco030.bin',bytes(738)+expected_preset)]))]))]),
                    'MOD3D.BIG':big([(b'caw30.v3o',b'geometry'),(b'level1.psh',b'texture')])
                }[name]
        assets=RosterResources(Disc(),lambda d:e.big_entries(d,occurrences=True),lambda d:e.decode_refpack(d)[0])
        textures,preset=assets.costume(30,3)
        self.assertEqual([r.data for r in textures],[b'a',b'b'])
        self.assertNotEqual(textures[0].path,textures[1].path)
        self.assertEqual(preset,expected_preset)
        self.assertEqual(len(assets.geometry()),1)
        with self.assertRaises(ValueError):assets.costume(30,2)

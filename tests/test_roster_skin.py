import struct
import unittest
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'src'))
from roster_skin import skin_selection, RosterSkin
from roster_resources import RosterResources, Resource
from material_binding import MaterialAtlas, binding_profile, restore_profile
import WCWSaveEditor as e
from test_disc_index import big


def palette(*words):
    return struct.pack('<256H', *words, *([0x7c00]*(256-len(words))))


def pup(w, h, pixels, pal):
    raw = bytearray(0x350+w*h)
    raw[0x310:0x314] = b'SHPP'
    struct.pack_into('<IHH', raw, 0x330, ((16+w*h)<<8)|0x41, w,h)
    raw[0x340:0x340+w*h] = pixels
    raw[0x340+w*h] = 0x23
    return bytes(raw)+pal


class RosterSkinTests(unittest.TestCase):
    def test_original_presets(self):
        data = (Path(__file__).resolve().parents[1]/'resources/costume_presets.bin').read_bytes()
        for i in range(64):
            for slot in range(4):
                preset=data[i*984+slot*246:i*984+(slot+1)*246]
                bank,name=skin_selection(preset)
                self.assertIn(bank, (1,2))
                self.assertTrue(name.endswith('.pal'))
                if i in (4,30,34,46,57):
                    self.assertEqual(name, {4:'SKINT106.pal',30:'SKINT101.pal',
                                           34:'SKINT101.pal',46:'SKINT103.pal',57:'SKINT106.pal'}[i])
        with self.assertRaises(ValueError):
            skin_selection(bytes(246))

    def test_lookup_and_composite_restore(self):
        # Archive member order deliberately differs from selector order.
        pale = palette(0x7fff,0x7fff)
        dark = palette(0x0842,0x1084)
        base = pup(2,2,b'\x00\x01\x00\x01',pale)
        overlay = pup(2,2,b'\x00\x01\x02\x03',palette(0x03e0,0x001f,0x83e0,0))
        def skin_archive(bank):
            return big([(f'skint{i}{bank:02d}.pup'.encode(),base) for i in range(8)])
        original = big([(b'skinpals.big',big([(b'SKINT106.pal', dark),(b'SKINT101.pal',pale)])),
                        (b'skint_01.big',skin_archive(1)),(b'skint_02.big',skin_archive(2))])
        class Disc:
            entries={'CAW_DATA.BIG':None}
            def read(self, name):return original
        assets=RosterResources(Disc(), lambda d:e.big_entries(d,occurrences=True), lambda d:e.decode_refpack(d)[0])
        preset=lambda body,skin:bytes([body,skin])+bytes(244)
        dark_ctx,name=assets.skin(preset(4,6))
        light_ctx,_=assets.skin(preset(4,1))
        self.assertEqual(name,'SKINT106.pal')
        female,_=assets.skin(preset(6,1))
        self.assertIn('skint_02.big',female.layers[0].path)
        r=Resource('costu040.big/[0] heads002.pup',overlay)
        a=dark_ctx.image(r)
        self.assertEqual(list(a.getdata()),[(16,16,16,255),(255,0,0,255),(16,16,16,255),(8,8,8,255)])
        self.assertNotEqual(a.tobytes(),light_ctx.image(r).tobytes())
        self.assertEqual(dark_ctx.image(r).tobytes(),a.tobytes()) # no cross-costume cache
        self.assertEqual(dark_ctx.image(dark_ctx.layers[0]).getpixel((0,0)),(16,16,16,255))
        # No skin substitution for an unknown family or uncertain dimensions.
        unknown=Resource('costu040.big/[1] other000.pup',overlay)
        self.assertEqual(dark_ctx.image(unknown).getpixel((0,0)),(0,255,0,255))
        ambiguous=Resource('costu040.big/[2] pants041.pup',overlay)
        self.assertEqual(dark_ctx.image(ambiguous).getpixel((0,0)),(0,255,0,255))
        model=Resource('model.v3o',b'model')
        atlas=MaterialAtlas()
        atlas.place(light_ctx.image(r),0,0,r.path)
        profile=binding_profile(model,[r],atlas)
        _,restored=restore_profile(profile,[model],[r],lambda _:None,decode_resource=dark_ctx.image)
        self.assertEqual(restored.image.crop((0,0,2,2)).tobytes(),a.tobytes())
        self.assertEqual(r.data,overlay)
        self.assertEqual(e.pup_palette_image(overlay,None).getpixel((0,0)),(0,255,0,255))

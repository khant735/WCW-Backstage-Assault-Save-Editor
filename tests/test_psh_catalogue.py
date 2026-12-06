import csv
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'src'))
import WCWSaveEditor as e
from psh_catalogue import TextureRecord, category, find_psh, group_records, psh_image_count
from test_disc_index import big
from test_psh_preview import shpp, indexed


class TextureCatalogueTests(unittest.TestCase):
    def test_scan_nested_and_duplicates(self):
        texture = shpp([indexed(0x41,2,1,b'\x02\x01'+b'\0'*6)])
        wrapped = b'\x10\xfb' + b'fixture'
        inner = big([(b'2.PSH',texture),(b'2.PSH',b'bad'),(b'10.psh',texture),(b'skip.tim',b'x')])
        roots = {'disc/FE_PINUP.BIG': lambda:big([(b'inner.big',wrapped),(b'wire.psh',texture)]),
                 'disc/HUD.BIG':lambda:big([(b'clock.psh',texture)]),
                 'C:\\extracted\\MOD3D.BIG\\001.psh':lambda:texture,
                 'bad.big':lambda:b'invalid',
                 'ignore.png':lambda:self.fail('Non-PSH root read')}
        records,errors=find_psh(roots,lambda d:e.big_entries(d,occurrences=True),lambda d:inner if d==wrapped else self.fail('unexpected compression'))
        self.assertEqual(len(records),6)
        self.assertEqual(len(errors),1)
        groups=group_records(records)
        numbered=groups['Numbered portrait candidates']
        self.assertEqual([r.filename for r in numbered],['2.PSH','2.PSH','10.psh'])
        self.assertEqual(len({r.path for r in numbered}),3)
        self.assertEqual({r.stored for r in numbered},{texture,b'bad'})
        self.assertEqual(len(groups['Numbered 3D archive textures']),1)
        self.assertEqual(len(groups['Wireframes']),1)
        self.assertEqual(len(groups['HUD and overlays']),1)

    def test_filename_categories(self):
        for filename,path,expected in [
            ('tranlogo.psh','FE_ONCE.BIG/tranlogo.psh','Logos and branding'),
            ('he_circ.psh','POPUP.BIG/he_circ.psh','Controller and help icons'),
            ('level70c.psh','MOD3D.BIG/level70c.psh','Arena / level textures'),
            ('L_BATH.psh','LOADSCRN.BIG/L_BATH.psh','Loading screens'),
            ('wcwicons.psh','DATA.BIG/wcwicons.psh','Icons'),
            ('arrow.psh','FE_MAIN.BIG/arrow.psh','Menu and interface textures'),
            ('123.psh','123.psh','Other numbered textures'),
        ]:
            self.assertEqual(category(filename,path),expected)

    def test_reference_named_psh_members(self):
        rows=csv.reader((e.RESOURCE_DIR/'Filelist.txt').read_text(encoding='utf-8').splitlines())
        records=[TextureRecord(r[2].split('/')[-1],r[2],b'') for r in rows
                 if len(r)==7 and r[-1]=='member' and r[2].casefold().endswith('.psh')]
        groups=group_records(records)
        self.assertEqual(len(records),637)
        self.assertEqual(sum(map(len,groups.values())),637)
        self.assertEqual(len(groups['Numbered portrait candidates']),58)
        self.assertEqual(len(groups['Numbered 3D archive textures']),321)

    def test_multi_image_count_and_decode(self):
        a=indexed(0x41,2,1,b'\x02\x01'+b'\0'*6)
        data=shpp([a,a])
        self.assertEqual(psh_image_count(data),2)
        im,meta=e.decode_asset_image(data,image_index=1)
        self.assertEqual(im.size,(2,1))
        self.assertEqual(meta['image_index'],1)
        with self.assertRaises(ValueError):
            psh_image_count(b'SHPP'+b'\0'*12)

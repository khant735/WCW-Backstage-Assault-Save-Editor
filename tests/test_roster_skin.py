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

    def test_ordered_multi_layer_regions_and_legacy_binding(self):
        dark = palette(0x0842,0x1084)
        base = pup(2,2,b'\x00\x01\x00\x01',dark)
        # Each layer reveals the layer below it at transparent sentinel pixels.
        head = pup(2,2,b'\x00\x01\x00\x00',palette(0x03e0,0x001f))
        beard = pup(2,2,b'\x00\x00\x01\x00',palette(0x83e0,0x7c00))
        arm = pup(2,2,b'\x01\x00\x00\x00',palette(0x83e0,0x7fff))
        elbow = pup(2,2,b'\x00\x00\x00\x01',palette(0x83e0,0x03ff))
        sources = [Resource(f'base/{i}',base) for i in range(8)]
        records = [Resource(f'costume/[{i}] {name}',raw) for i,(name,raw) in enumerate([
            ('heads002.pup',head),('faceh001.pup',beard),
            ('armmi008.pup',arm),('elbwp004.pup',elbow),
            ('armmi108.pup',arm),('elbwp004.pup',elbow)])]
        preset = bytes([4,6])+bytes(244)
        skin = RosterSkin(dark,sources,lambda raw:raw)
        resources = RosterResources(None,None,None)
        regions = resources.costume_regions(records,preset,skin)
        by_name = {r.path.rsplit(' - ',1)[1]:r for r in regions}
        self.assertEqual(len(regions),10) # no separate hair layer in this costume
        expected = [(16,16,16,255),(255,0,0,255),(0,0,255,255),(32,32,32,255)]
        self.assertEqual(list(skin.image(by_name['Head']).getdata()),expected)
        self.assertEqual(list(skin.image(records[0]).getdata()),expected)
        self.assertEqual(list(skin.image(records[1]).getdata()),expected)
        self.assertNotEqual(skin.layer_image(records[1]).tobytes(),skin.image(records[1]).tobytes())
        self.assertEqual(skin.image(by_name['Arm 1']).getpixel((1,1)),(255,255,0,255))
        self.assertEqual(skin.image(by_name['Arm 2']).getpixel((1,1)),(255,255,0,255))
        self.assertEqual(skin.image(by_name['Arm 3']).getpixel((1,1)),(32,32,32,255))
        self.assertNotEqual(by_name['Arm 1'].data,by_name['Arm 2'].data)
        model=Resource('model.v3o',b'model')
        atlas=MaterialAtlas()
        atlas.place(skin.image(by_name['Head']),0,0,by_name['Head'].path)
        profile=binding_profile(model,regions,atlas)
        _,restored=restore_profile(profile,[model],regions,lambda _:None,decode_resource=skin.image)
        self.assertEqual(atlas.image.tobytes(),restored.image.tobytes())
        # A derived binding must invalidate if any constituent layer changes.
        changed=records.copy()
        changed[1]=Resource(records[1].path,head)
        new_regions=resources.costume_regions(changed,preset,skin)
        with self.assertRaisesRegex(ValueError,'changed resource'):
            restore_profile(profile,[model],new_regions,lambda _:None,decode_resource=skin.image)

    def test_shared_face_paint_lookup_and_head_order(self):
        base = pup(2,2,b'\x00'*4,palette(0x0842))
        face = pup(2,2,b'\x01\x00\x00\x00',palette(0x03e0,0x001f))
        paint = pup(2,2,b'\x01\x01\x00\x01',palette(0x03e0,0x7fff))
        red = pup(2,2,b'\x01\x01\x00\x01',palette(0x03e0,0x001f))
        hair = pup(2,2,b'\x00\x00\x00\x01',palette(0x83e0,0x0421))
        def preset(mask):
            return bytes([4,6,0,0,0,mask])+bytes(240)
        costume = big([(b'heads002.pup',face),(b'hair_101.pup',hair),
                       (b'abs__001.pup',face)])
        original = {
            'COSTUMES.BIG':big([(f'costu58{i}.big'.encode(),costume) for i in range(4)]),
            'CAW_DATA.BIG':big([(b'cawbin.big',big([(b'cawcobin.big',
                            big([(b'cawco058.bin',b''.join(preset(i) for i in (1,2,0,3)))]))]))]),
            'CAW_PSX.BIG':big([(b'masks002.pup',red),(b'masks001.pup',paint)]),
        }
        class Disc:
            entries=original
            def read(self, name):return original[name]
        assets = RosterResources(Disc(),lambda d:e.big_entries(d,occurrences=True),lambda d:e.decode_refpack(d)[0])
        from roster_skin import member_name
        records, selected = assets.costume(58,0)
        self.assertEqual([member_name(r.path) for r in records],
                         ['heads002.pup','masks001.pup','hair_101.pup','abs__001.pup'])
        self.assertTrue(records[1].path.startswith('CAW_PSX.BIG/'))
        self.assertEqual(records[1].data,paint)
        self.assertEqual(assets.face_paint(records,selected),records)
        ctx = RosterSkin(palette(0x0842),[Resource(f'base/{i}',base) for i in range(8)],lambda d:d)
        regions = assets.costume_regions(records, selected, ctx)
        self.assertEqual(list(ctx.image(regions[0]).getdata()),
                         [(255,255,255,255),(255,255,255,255),(16,16,16,255),(8,8,8,255)])
        self.assertEqual(ctx.image(records[1]).tobytes(),ctx.image(regions[0]).tobytes())
        second,_=assets.costume(58,1)
        self.assertEqual(second[1].data,red)
        unpainted,_=assets.costume(58,2)
        self.assertEqual(len(unpainted),3)
        with self.assertRaisesRegex(ValueError,'Missing or ambiguous member: masks003.pup'):
            assets.costume(58,3)

    def test_booker_t_native_face_paint_recolour(self):
        from hashlib import sha256
        from roster_skin import (face_paint_parameters, face_paint_palette,
                                 INVERSE_BRIGHTNESS, native_brightness)
        # Original Big Sexy RAM capture: inverse curve at *8010FE44,
        # and forward curve at 80113658. Both reproduce all 256 bytes.
        self.assertEqual(sha256(INVERSE_BRIGHTNESS).hexdigest(),
                         '3cea15b1f509f810898f67f75f8a97d6e9abb7bbc41363d1d97d55f965a7031c')
        self.assertEqual(sha256(bytes(native_brightness(128,i) for i in range(256))).hexdigest(),
                         'b8b2199c2deb53463d15db11b076b4aeec31a0a5cdb93ca6f4da128100326658')
        presets=(Path(__file__).resolve().parents[1]/'resources/costume_presets.bin').read_bytes()
        booker=[presets[4*984+i*246:4*984+(i+1)*246] for i in range(4)]
        for p in booker[:2]:
            self.assertEqual(p[5],34)
            self.assertEqual(face_paint_parameters(p),(bytes.fromhex('ffde0039'),bytes(4),bytes(4)))
        sting=presets[58*984:58*984+246]
        self.assertEqual(face_paint_parameters(sting),(bytes(4),)*3)
        # The original MIPS routine yields 0085, 010A on the synthetic
        # grey entries; transparent and unmasked colours must not change.
        raw=bytearray(pup(2,2,b'\x00\x01\x02\x03',palette(0x03e0,0x4210,0x6318,0x7c00)))
        raw[0]=1
        raw[0x10:0x13]=b'\xff'*3
        raw[0x10+25]=255  # outside the native 25-colour descriptor
        adjusted=face_paint_palette(raw,booker[0])
        self.assertEqual(struct.unpack('<256H',adjusted)[:4],(0x03e0,0x0085,0x010a,0x7c00))
        self.assertEqual(struct.unpack_from('<H',adjusted,50)[0],0x7c00)
        self.assertEqual(face_paint_palette(raw,booker[1]),adjusted)
        self.assertIsNone(face_paint_palette(raw,sting))
        self.assertIsNone(face_paint_palette(raw,booker[2]))

        base=pup(2,2,b'\x00'*4,palette(0x0842))
        layers=[Resource(f'base/{i}',base) for i in range(8)]
        mask=Resource('CAW_PSX.BIG/[990] masks022.pup',bytes(raw))
        head=Resource('COSTUMES.BIG/costu040.big/[0] heads002.pup',
                      pup(2,2,b'\x00'*4,palette(0x03e0)))
        records=[head,mask]
        dark=palette(0x0842)
        skin=RosterSkin(dark,layers,lambda d:d,booker[0])
        assets=RosterResources(None,None,None)
        regions=assets.costume_regions(records,booker[0],skin)
        expected=[(16,16,16,255),(41,32,0,255),(82,65,0,255),(0,0,255,255)]
        self.assertEqual(list(skin.image(regions[0]).getdata()),expected)
        self.assertEqual(list(skin.layer_image(mask).getdata()),expected)
        # Default colour parameters are a no-op. The unmodified generic PUP
        # reader is still available for diagnostic source inspection.
        unchanged=RosterSkin(dark,layers,lambda d:d,sting)
        self.assertEqual(unchanged.layer_image(mask).getpixel((1,0)),(131,131,131,255))
        # A later default mask restores the original palette for overlapping
        # source indices, as in 800EAFD0.
        raw[0]=2
        raw[0x110+1]=255
        overlap=face_paint_palette(raw,booker[0])
        self.assertEqual(struct.unpack('<256H',overlap)[:4],(0x03e0,0x4210,0x010a,0x7c00))

    def test_hogan_and_sting_fourth_costume_palette(self):
        from roster_skin import colour_parameters, masked_palette
        presets=(Path(__file__).resolve().parents[1]/'resources/costume_presets.bin').read_bytes()
        def preset(wrestler, slot):
            start=wrestler*984+slot*246
            return presets[start:start+246]
        hogan, sting = preset(29,3), preset(58,3)
        self.assertEqual((hogan[13],hogan[28],sting[28]),(9,34,56))
        self.assertEqual(colour_parameters(hogan,13),(bytes.fromhex('ffe70099'),bytes(4)))
        self.assertEqual(colour_parameters(hogan,28),(bytes.fromhex('ffe70099'),bytes(4),bytes(4)))
        self.assertEqual(colour_parameters(sting,28),tuple(bytes.fromhex(p) for p in
                         ('00e73980','ce00002f','00ef296a')))
        raw=bytearray(pup(4,2,bytes([0,1,2,3,4,5,26,30]),
                         palette(0x03e0,0x4210,0x6318,0x4210,0x4210,0x7c00,*([0x4210]*25))))
        raw[0]=3
        for mask, indices in enumerate(([0,1,2,26,30],[3],[4])):
            for i in indices:
                raw[0x10+256*mask+i]=255
        raw=bytes(raw)
        # These are synthetic source palettes, with the real costume tuples.
        # Shirt source entries 26/30 participate; pants entries 26/30 do not.
        indices=(0,1,2,3,4,5,26,30)
        expected={
            (29,3,13):(0x03e0,0x0dae,0x0e75,0x4210,0x4210,0x7c00,0x0dae,0x0dae),
            (29,3,28):(0x03e0,0x0d6c,0x0e33,0x4210,0x4210,0x7c00,0x4210,0x4210),
            (58,3,28):(0x03e0,0x0900,0x0e00,0x0006,0x09a0,0x7c00,0x4210,0x4210),
            (58,2,28):(0x03e0,0x4210,0x6318,0x2234,0x3d05,0x7c00,0x4210,0x4210),
        }
        for (w,slot,group),words in expected.items():
            adjusted=masked_palette(raw,colour_parameters(preset(w,slot),group),
                                    32 if group==13 else 25)
            self.assertEqual(tuple(struct.unpack_from('<H',adjusted,i*2)[0] for i in indices),words)
        self.assertIsNone(masked_palette(raw,colour_parameters(preset(29,2),13),32))

        dark=palette(0x0842)
        base=pup(4,2,bytes(8),dark)
        layers=[Resource(f'base/{i}',base) for i in range(8)]
        assets=RosterResources(None,None,None)
        for w,slot in ((29,3),(58,3),(58,2),(29,2)):
            p=preset(w,slot)
            names=([('Torso front',f'tshir0{p[13]:02x}.pup',13),
                    ('Torso back',f'tshir1{p[13]:02x}.pup',13)] if w==29 else [])
            names += [('Legs front',f'pants0{p[28]:02x}.pup',28),
                      ('Legs back',f'pants1{p[28]:02x}.pup',28)]
            records=[Resource(f'costu{w:02d}{slot}.big/[{i}] {name}',raw)
                     for i,(_,name,_) in enumerate(names)]
            # pants0 can also be a head overlay, so provide torso markers
            # before the legs if no shirt is selected.
            if w==58:
                records.insert(0,Resource('costume/[torso] abs__0ff.pup',
                                        pup(4,2,bytes(8),palette(0x03e0))))
            skin=RosterSkin(dark,layers,lambda d:d,p)
            regions=assets.costume_regions(records,p,skin)
            by_name={r.path.rsplit(' - ',1)[1]:r for r in regions}
            for (region,name,group),record in zip(names,records[-len(names):]):
                spec=skin.layer_colour_specs[record.path]
                self.assertEqual(spec,(group,32 if group==13 else 25))
                image=skin.image(by_name[region])
                self.assertEqual(image.getpixel((0,0)),(16,16,16,255))
                self.assertEqual(image.getpixel((1,1)),(0,0,255,255))
                words=expected.get((w,slot,group))
                if words:
                    pixel=words[1]
                    rgba=tuple(((pixel>>shift)&31)*255//31 for shift in (0,5,10))+(255,)
                    self.assertEqual(image.getpixel((1,0)),rgba)
                    self.assertEqual(skin.layer_image(record).getpixel((1,0)),rgba)
                self.assertEqual(record.data,raw)

    def test_colour_group_mapping(self):
        import csv
        from roster_skin import COLOUR_GROUPS, region_colour_specs
        root=Path(__file__).resolve().parents[1]
        with (root/'resources/group_mapping.csv').open(newline='') as f:
            rows=csv.DictReader(f)
            self.assertEqual(COLOUR_GROUPS,{int(r['group']):(int(r['parameter_source_offset'],16),
                             int(r['parameter_count'])) for r in rows
                             if int(r['group'])!=1 and int(r['parameter_count'])})
        p=bytearray(246)
        p[34:38]=bytes([1,2,3,4])
        self.assertEqual(region_colour_specs('Legs front',
            ['tatle001.pup','tatle002.pup','kneep003.pup','kneep004.pup'],p),
            [(34,3),(35,3),(36,7),(37,7)])
        self.assertEqual(region_colour_specs('Feet',['kneep204.pup'],p),[(37,7)])
        self.assertEqual(region_colour_specs('Torso front',['lgoch001.pup'],p),[(18,16)])
        self.assertEqual(region_colour_specs('Torso back',['lgoch001.pup'],p),[None])
        self.assertEqual(region_colour_specs('Arm 2',['tatar001.pup'],p),[(27,5)])

    def test_rear_leg_preview_orientation_separate_from_atlas(self):
        from PIL import Image
        dark=palette(0x0842)
        # Asymmetric source colour and skin pixels expose horizontal mirroring
        # and verify that whole composed rows (not only lettering) are flipped.
        base=pup(3,2,bytes(6),dark)
        layers=[Resource(f'base/{i}',base) for i in range(8)]
        raw=pup(3,2,bytes([0,1,2,2,0,1]),palette(0x03e0,0x001f,0x7c00))
        presets=(Path(__file__).resolve().parents[1]/'resources/costume_presets.bin').read_bytes()
        assets=RosterResources(None,None,None)
        for wrestler,slot,front,back in ((51,0,'pants007.pup','pants107.pup'),
                                          (53,0,'pants044.pup','pants144.pup'),
                                          (29,1,'belts002.pup','belts102.pup')):
            start=wrestler*984+slot*246
            preset=presets[start:start+246]
            records=[Resource('costume/[0] abs__0ff.pup',base),
                     Resource('costume/[1] '+front,raw),
                     Resource('costume/[2] '+back,raw)]
            skin=RosterSkin(dark,layers,lambda x:x,preset)
            regions=assets.costume_regions(records,preset,skin)
            by_name={r.path.rsplit(' - ',1)[1]:r for r in regions}
            rear=by_name['Legs back']
            for record in (rear,records[2],layers[6]):
                self.assertTrue(skin.preview_mirrored(record))
                for individual in (False,True) if record!=rear else (False,):
                    native=skin.layer_image(record) if individual else skin.image(record)
                    expected=native.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                    self.assertEqual(skin.preview_image(record,individual).tobytes(),expected.tobytes())
                    self.assertEqual(skin.preview_image(record,individual,False).tobytes(),native.tobytes())
            self.assertFalse(skin.preview_mirrored(records[1]))
            self.assertFalse(skin.preview_mirrored(by_name['Torso back']))
            self.assertEqual(skin.preview_image(records[1]).tobytes(),skin.image(records[1]).tobytes())
            self.assertNotEqual(skin.preview_image(rear).tobytes(),skin.image(rear).tobytes())
            self.assertEqual(records[2].data,raw)
            # Atlas bindings continue to use the native, unmirrored pixels.
            atlas=MaterialAtlas()
            atlas.place(skin.image(rear),0,0,rear.path)
            self.assertEqual(atlas.image.crop((0,0,3,2)).tobytes(),skin.image(rear).tobytes())

    def test_actual_archive_inventory_order(self):
        import csv
        from collections import defaultdict
        from roster_skin import partition_costume_layers, region_colour_specs, REGION_LAYOUT, colour_parameters
        root=Path(__file__).resolve().parents[1]
        presets=(root/'resources/costume_presets.bin').read_bytes()
        inventory=defaultdict(list)
        for path in sorted((root/'docs/research/disc-index').glob('COSTUMES.BIG.part*.csv')):
            with path.open(newline='',encoding='utf-8') as f:
                for row in csv.DictReader(f):
                    parts=row['path'].split('/')
                    if len(parts)==3:
                        inventory[parts[1]].append((int(row['ordinal_path'].split('/')[1]),parts[2]))
        self.assertEqual(len(inventory),256)
        shared=set()
        for path in sorted((root/'docs/research/disc-index').glob('CAW_PSX.BIG.part*.csv')):
            with path.open(newline='',encoding='utf-8') as f:
                for row in csv.DictReader(f):
                    shared.add(row['path'].rsplit('/',1)[-1].lower())
        class IndexedResources(RosterResources):
            def archive(self,name):
                self.assert_name = name
                return b''
            def member(self,data,path,name):
                if name.lower() not in shared:
                    raise ValueError(name)
                return Resource(f'{path}/[0] {name}',b'')
        assets=IndexedResources(None,None,None)
        from roster_skin import member_name
        count=painted=coloured=0
        reported_rear=set()
        for name,rows in inventory.items():
            index=int(name[5:8]); wrestler,slot=divmod(index,10)
            preset=presets[wrestler*984+slot*246:wrestler*984+(slot+1)*246]
            paths=[path for _,path in sorted(rows)]
            spans=partition_costume_layers(paths,preset)
            self.assertEqual([i for start,end in spans for i in range(start,end)],list(range(len(paths))),name)
            count+=len(paths)
            for (region,_,_), (first,end) in zip(REGION_LAYOUT,spans):
                for path in paths[first:end]:
                    if path.lower() in ('pants107.pup','pants144.pup','belts102.pup'):
                        self.assertEqual(region,'Legs back')
                        reported_rear.add((name,path.lower()))
            for (region,_,_), (first,end) in zip(REGION_LAYOUT,spans):
                for path,spec in zip(paths[first:end],region_colour_specs(region,paths[first:end],preset)):
                    if spec is None:
                        continue
                    group,source_count=spec
                    self.assertIn(source_count,(2,3,5,7,8,10,12,15,16,20,22,25,32))
                    if not path.lower().startswith('hair_1'):
                        self.assertEqual(int(path[6:8],16),preset[group],(name,path,group))
                    if any(any(p) for p in colour_parameters(preset,group)):
                        coloured+=1
            records=[Resource(f'{name}/[{i}] {path}',b'') for i,path in enumerate(paths)]
            updated=assets.face_paint(records,preset)
            if preset[5]:
                painted+=1
                mask_name=f'masks{preset[5]:03x}.pup'
                self.assertNotIn(mask_name,[member_name(r.path) for r in records])
                self.assertEqual(len(updated),len(records)+1)
                resulting_spans=partition_costume_layers([r.path for r in updated],preset)
                first,end=resulting_spans[0]
                self.assertIn(mask_name,[member_name(r.path) for r in updated[first:end]],name)
                self.assertEqual([r for r in updated if not r.path.startswith('CAW_PSX.BIG/')],records)
            else:
                self.assertEqual(updated,records)
        self.assertEqual(painted,24)
        self.assertEqual(count,4241)
        self.assertEqual(reported_rear,{('costu510.big','pants107.pup'),('costu511.big','pants107.pup'),
                                        ('costu530.big','pants144.pup'),('costu531.big','pants144.pup'),
                                        ('costu291.big','belts102.pup')})
        self.assertGreater(coloured,0)
        with self.assertRaisesRegex(ValueError,'ambiguous'):
            partition_costume_layers(['other000.pup'],bytes(246))

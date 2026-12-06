import csv
import tempfile
from PIL import Image
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'src'))
import WCWSaveEditor as e
from psh_catalogue import TextureRecord, catalogue_groups, load_arena_map, arena_mapping, category, find_psh, group_records, psh_image_count, psh_image_names, export_psh_pngs, unwrap_psh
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
            ('L_BATH.psh','LOADSCRN.BIG/L_BATH.psh','Loading screens – Lost'),
            ('l_bath.psh','l_bath.psh','Loading screens – Lost'),
            ('W_BATH.psh','LOADSCRN.BIG/W_BATH.psh','Loading screens – Won'),
            ('w_bath.psh','w_bath.psh','Loading screens – Won'),
            ('bath.psh','LOADSCRN.BIG/bath.psh','Loading screens – General'),
            ('wcwicons.psh','DATA.BIG/wcwicons.psh','Save icons'),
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

    def test_arena_reference_groups(self):
        mapping=load_arena_map(e.RESOURCE_DIR/'arena_texture_map.csv')
        rows=csv.reader((e.RESOURCE_DIR/'Filelist.txt').read_text(encoding='utf-8').splitlines())
        records=[TextureRecord(r[2].split('/')[-1],r[2],b'') for r in rows
                 if len(r)==7 and r[-1]=='member' and r[2].casefold().endswith('.psh')]
        groups=catalogue_groups(records,mapping)
        self.assertEqual(sum(map(len,groups.values())),637)
        self.assertEqual(len(mapping),64)
        for arena in ('Bathroom','The Block','Loading Bay','Locker Room','Broadcast Room','Parking Garage','Truck Area'):
            for kind in ('General','Lost','Won'):
                self.assertEqual(len(groups[('Arena textures','Named arenas',arena,kind)]),1)
        for level,count in enumerate((4,4,4,4,8,8,4),1):
            prefix=('Arena textures','Level IDs (arena names unverified)',f'Level {level}')
            self.assertEqual(len(groups[prefix+('Base textures',)]),1)
            self.assertEqual(len(groups[prefix+('State variants',)]),count)
        self.assertEqual(len(groups[('Numbered 3D archive textures (arena unverified)',)]),321)
        self.assertEqual(len(groups[('Loading screens – Won',)]),2)
        self.assertEqual(len(groups[('Loading screens – General',)]),3)
        for name in ('W_PARKADE.PSH','l_parkad.psh','PARKAD.psh'):
            self.assertEqual(arena_mapping(TextureRecord(name,'LOADSCRN.BIG/'+name,b''),mapping)['arena'],'Parking Garage')
        self.assertIsNone(arena_mapping(TextureRecord('bath.psh','FE_MAIN.BIG/bath.psh',b''),mapping))
        self.assertIsNone(arena_mapping(TextureRecord('001.psh','MOD3D.BIG/001.psh',b''),mapping))
        recovered=Path(__file__).resolve().parents[1]/'research/recovered-text/WCW15B30_level_state_mapping.csv'
        for row in csv.DictReader(recovered.read_text().splitlines()[2:]):
            self.assertEqual(mapping[('mod3d.big',row['filename'])]['runtime_state_hex'],row['runtime_state_hex'])

    def test_embedded_pup_scan_and_preview(self):
        import struct
        block=indexed(0x41,4,4,bytes([1,2,1,2]*4))
        embedded=struct.pack('<4sII4s4sI',b'SHPP',32+len(block),1,b'GIMX',b'hd01',32)+b'Buy ERTS'+block
        pup=bytes(0x310)+embedded
        compressed=b'\x10\xfb'+len(pup).to_bytes(3,'big')
        for start in range(0,len(pup),112):
            chunk=pup[start:start+112]
            compressed+=bytes([224+len(chunk)//4-1])+chunk
        compressed+=b'\xfc'
        roots={'COSTUMES.BIG':lambda:big([(b'costu001.big',big([(b'heads001.pup',compressed),(b'heads001.pup',compressed),(b'bad.pup',b'bad')]))]),
               'CAW_PSX.BIG/HEADS001.PUP':lambda:pup,
               'loose.pup':lambda:pup}
        records,errors=find_psh(roots,lambda d:e.big_entries(d,occurrences=True), lambda d:e.decode_refpack(d)[0])
        self.assertEqual(len(records),4)
        self.assertEqual(len(errors),1)
        self.assertEqual(len({r.path for r in records}),4)
        self.assertTrue(all(r.path.endswith('/embedded.psh') and r.stored==embedded for r in records))
        groups=catalogue_groups(records,{})
        self.assertEqual(len(groups[('Embedded PUP textures','COSTUMES.BIG','heads')]),2)
        self.assertEqual(len(groups[('Embedded PUP textures','CAW_PSX.BIG','heads')]),1)
        self.assertEqual(len(groups[('Embedded PUP textures','Other PUP files','loose')]),1)
        im,meta=e.decode_asset_image(records[0].stored)
        self.assertEqual(im.size,(4,4))
        self.assertEqual(im.getpixel((0,0)),(255,0,0,255))

    def test_reference_pup_member_counts(self):
        from collections import Counter
        rows=csv.reader((e.RESOURCE_DIR/'Filelist.txt').read_text(encoding='utf-8').splitlines())
        counts=Counter(r[0] for r in rows if len(r)==7 and r[-1]=='member' and r[2].casefold().endswith('.pup'))
        self.assertEqual(counts,{'CAW_PSX.BIG':1622,'CAW_DATA.BIG':16,'COSTUMES.BIG':4241})

    def test_multi_image_count_and_decode(self):
        a=indexed(0x41,2,1,b'\x02\x01'+b'\0'*6)
        data=shpp([a,a])
        self.assertEqual(psh_image_count(data),2)
        im,meta=e.decode_asset_image(data,image_index=1)
        self.assertEqual(im.size,(2,1))
        self.assertEqual(meta['image_index'],1)
        with self.assertRaises(ValueError):
            psh_image_count(b'SHPP'+b'\0'*12)

    def test_internal_names_and_multi_export(self):
        a=indexed(0x41,2,1,b'\x02\x01'+b'\0'*6)
        raw=bytearray(shpp([a,a,a]))
        for i,name in enumerate((b'0000',b'0001',b'0002')):
            raw[16+8*i:20+8*i]=name
        data=bytes(raw)
        self.assertEqual(psh_image_names(data),('0000','0001','0002'))
        self.assertEqual(unwrap_psh(b'\x10\xfb',lambda _:data),data)
        with tempfile.TemporaryDirectory() as folder:
            root,written,errors=export_psh_pngs(data,'wcwicons.psh',folder,e.decode_asset_image)
            self.assertEqual(errors,[])
            self.assertEqual([p.name for p in written],['0000_0000.png','0001_0001.png','0002_0002.png'])
            for p in written:
                with Image.open(p) as im:
                    self.assertEqual(im.size,(2,1))
            second,_,_=export_psh_pngs(data,'wcwicons.psh',folder,e.decode_asset_image)
            self.assertNotEqual(root,second)
            self.assertTrue(all(p.exists() for p in written))
        with self.assertRaises(ValueError):
            psh_image_names(data[:-1])

    def test_export_retains_valid_images_when_one_fails(self):
        a=indexed(0x41,2,1,b'\x02\x01'+b'\0'*6)
        data=shpp([a,a,a])
        def decode(data,image_index):
            if image_index==1:raise ValueError('Unsupported mode')
            return e.decode_asset_image(data,image_index=image_index)
        with tempfile.TemporaryDirectory() as folder:
            root,written,errors=export_psh_pngs(data,'multi.psh',folder,decode)
            self.assertEqual(len(written),2)
            self.assertEqual(errors,[(1,'Unsupported mode')])
            self.assertEqual(len(list(root.iterdir())),2)

    def test_tk_catalogue_multi_image_smoke(self):
        import tkinter as tk
        from tkinter import ttk
        from unittest.mock import patch
        from image_preview import ImagePreview
        try:
            root=tk.Tk()
        except tk.TclError:
            self.skipTest('No graphical display available')
        def descendants(widget):
            for child in widget.winfo_children():
                yield child
                yield from descendants(child)
        def menu_invoke(window,title,label):
            button=next(w for w in descendants(window) if isinstance(w,ttk.Menubutton) and w.cget('text')==title)
            menu=window.nametowidget(str(button.cget('menu')))
            for i in range(menu.index('end')+1):
                if menu.entrycget(i,'label')==label:
                    menu.invoke(i);return
            self.fail('Missing menu entry: '+label)
        try:
            with tempfile.TemporaryDirectory() as folder:
                a=indexed(0x41,2,1,b'\x02\x01'+b'\0'*6)
                (Path(folder)/'wcwicons.psh').write_bytes(shpp([a,a,a]))
                e.game_assets(root);root.update()
                dlg=root._wcw_active_child
                with patch.object(e.filedialog,'askdirectory',return_value=folder):
                    menu_invoke(dlg,'Open','Open extracted directory')
                menu_invoke(dlg,'Preview','.psh texture finder / viewer')
                root.update()
                win=dlg._wcw_active_child
                tree=next(w for w in descendants(win) if isinstance(w,ttk.Treeview))
                group=tree.get_children()[0]
                self.assertIn('Save icons',tree.item(group,'text'))
                file=tree.get_children(group)[0]
                children=tree.get_children(file)
                self.assertEqual(len(children),3)
                tree.item(group,open=True);tree.item(file,open=True)
                tree.selection_set(children[2]);root.update()
                viewer=next(w for w in descendants(win) if isinstance(w,ImagePreview))
                picker=next(w for w in descendants(win) if isinstance(w,ttk.Spinbox))
                self.assertEqual(picker.get(),'2')
                self.assertEqual(viewer.panes[0].image.size,(2,1))
                play=next(w for w in descendants(win) if isinstance(w,ttk.Button) and w.cget('text')=='Play animation')
                self.assertEqual(str(play.cget('state')),'normal')
                play.invoke()
                done=tk.BooleanVar(value=False)
                root.after(320,lambda:done.set(True))
                root.wait_variable(done)
                self.assertEqual(picker.get(),'0')
                play.invoke()
                win.destroy();root.update()
        finally:
            root.destroy()

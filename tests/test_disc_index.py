import hashlib
import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'src'))
import WCWSaveEditor as e
from disc_index import export_raw, safe_component


def big(entries):
    end=16+sum(9+len(n) for n,_ in entries)
    table=bytearray();data=bytearray()
    for name,payload in entries:
        table+=struct.pack('>II',end+len(data),len(payload))+name+b'\0';data+=payload
    return struct.pack('>4sIII',b'BIGF',end+len(data),len(entries),end)+table+data


def iso_record(name,lba,size,flags=0):
    r=bytearray(33+len(name)+(len(name)%2==0));r[0]=len(r)
    r[2:10]=struct.pack('<I',lba)+struct.pack('>I',lba)
    r[10:18]=struct.pack('<I',size)+struct.pack('>I',size)
    r[25]=flags;r[28:32]=b'\1\0\0\1';r[32]=len(name);r[33:33+len(name)]=name
    return r


class DiscTests(unittest.TestCase):
    def test_map(self):
        index=e.DiscIndex(e.RESOURCE_DIR/'Filelist.txt')
        self.assertEqual((len(index.roots),len(index.members),len(index.records)),(20,7378,8075))
        self.assertEqual((e.RESOURCE_DIR/'Filelist.txt').read_bytes(),(e.RESOURCE_DIR.parent/'docs/research/disc-index/Filelist.txt').read_bytes())
    def test_recursive_raw(self):
        data=big([(b'same',b'abc'),(b'same',big([(b'../CON',b'xyz')]))])
        with tempfile.TemporaryDirectory() as folder:
            p=Path(folder)/'outer.big'
            self.assertEqual(export_raw(data,p,e.resource_children,True),4)
            self.assertEqual(p.read_bytes(),data)
            self.assertEqual((p.with_name('outer.big.members')/'000000_same').read_bytes(),b'abc')
            self.assertEqual((p.with_name('outer.big.members')/'000001_same.members'/'000000__CON').read_bytes(),b'xyz')
            with self.assertRaises(FileExistsError):export_raw(b'bad',p,e.resource_children)
    def test_iso_and_cue(self):
        sectors=[bytearray(2048) for _ in range(25)]
        p=sectors[16];p[:7]=b'\1CD001\1';p[156:190]=iso_record(b'\0',20,2048,2)
        data=iso_record(b'SLUS_012.74;1',21,3)+iso_record(b'ASSET.BIG;1',22,4)
        sectors[20][:len(data)]=data;sectors[21][:3]=b'exe';sectors[22][:4]=b'asset'[:4]
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder); p=base/'test.iso';p.write_bytes(b''.join(sectors))
            self.assertEqual(e.PSXDisc(p).read('ASSET.BIG'),b'asse')
            raw=base/'test.bin';raw.write_bytes(b''.join(b'\0'+b'\xff'*10+b'\0'+b'\0'*3+b'\2'+b'\0'*8+s+b'\0'*280 for s in sectors))
            cue=base/'test.cue';cue.write_text('FILE "test.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n')
            self.assertEqual(e.PSXDisc(cue).read('SLUS_012.74'),b'exe')
    @unittest.skipUnless(os.environ.get('WCW_TEST_DISC'),'Original disc not supplied')
    def test_original_disc(self):
        d=e.PSXDisc(os.environ['WCW_TEST_DISC']);i=e.DiscIndex(e.RESOURCE_DIR/'Filelist.txt')
        self.assertEqual(len(d.entries),76)
        self.assertEqual(sum(1 for _ in i.verified(d,e.big_entries,True)),15473)
        for n,(lba,size) in d.entries.items():
            data=d.read(n)
            self.assertEqual(len(data),((size+2047)//2048)*2352 if n.endswith('.XA') else size)

    def test_original_structure(self):
        class FakeDisc:
            entries={'COSTUMES.BIG':(10,0),'FMV/0.XA':(20,3),'SYSTEM.CNF':(21,4)}
            def read(self,name):
                return {
                    'COSTUMES.BIG':big([(b'costu000.big',big([(b'heads01B.pup',b'abc'),(b'HEADS01B.PUP',b'def')])),(b'other.dat',b'xyz')]),
                    'FMV/0.XA':b'raw','SYSTEM.CNF':b'boot'}[name]
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)/'game'
            counts,errors=e.export_game_structure(FakeDisc(),root,e.resource_children)
            self.assertEqual(errors,[])
            self.assertEqual(counts,dict(files=5,containers=2,roots=3))
            self.assertEqual((root/'COSTUMES.BIG/costu000.big/heads01B.pup').read_bytes(),b'abc')
            self.assertEqual((root/'COSTUMES.BIG/costu000.big/HEADS01B__1.PUP').read_bytes(),b'def')
            self.assertEqual((root/'FMV/0.XA').read_bytes(),b'raw')
            self.assertEqual((root/'SYSTEM.CNF').read_bytes(),b'boot')
            self.assertEqual((root/'_original_archives/COSTUMES.BIG.stored').read_bytes(),FakeDisc().read('COSTUMES.BIG'))
            with self.assertRaises(FileExistsError):
                e.export_game_structure(FakeDisc(),root,e.resource_children)

import sys
import struct
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'src'))
import WCWSaveEditor as e


def shpp(blocks):
    offset=16+8*len(blocks)
    table=b''
    for i,block in enumerate(blocks):
        table+=struct.pack('<4sI',str(i).encode(),offset)
        offset+=len(block)
    return struct.pack('<4sII4s',b'SHPP',offset,len(blocks),b'GIMX')+table+b''.join(blocks)


def indexed(mode,w,h,plane):
    n=256 if mode&1 else 16
    if mode&128:
        raw=plane
        plane=b'\x10\xfb'+len(raw).to_bytes(3,'big')
        for i in range(0,len(raw),112):
            chunk=raw[i:i+112]
            plane+=bytes([224+len(chunk)//4-1])+chunk
        plane+=b'\xfc'
    palette=struct.pack('<I6H',0x23,n,1,n,0,0,0)+struct.pack('<'+str(n)+'H',0,31,31<<5,*([0]*(n-3)))
    return struct.pack('<I6H',((16+len(plane))<<8)|mode,w,h,0,0,0,0)+plane+palette


class PSHPreviewTests(unittest.TestCase):
    def test_femwire_layout(self):
        w,h=229,147
        plane=(bytes([1])*w+b'\2')*h+b'\0'*14
        im,meta=e.decode_asset_image(shpp([indexed(0xc1,w,h,plane)]))
        self.assertEqual(im.size,(229,147))
        self.assertEqual(im.getpixel((228,146)),(255,0,0,255))
        self.assertEqual(meta['mode'],'0xc1')
    def test_multi_image(self):
        a=indexed(0x40,3,1,b'\x21\x01'+b'\0'*6)
        b=indexed(0x41,2,1,b'\x02\x01'+b'\0'*6)
        data=shpp([a,b])
        im,meta=e.decode_asset_image(data,image_index=1)
        self.assertEqual(meta['images'],2)
        self.assertEqual(im.getpixel((0,0)),(0,255,0,255))
        im,_=e.decode_asset_image(data)
        self.assertEqual(list(im.getdata()),[(255,0,0,255),(0,255,0,255),(255,0,0,255)])
    def test_direct_and_invalid(self):
        b=struct.pack('<I6H',0x42,1,1,0,0,0,0)+struct.pack('<H',31<<10)
        im,_=e.decode_asset_image(shpp([b]))
        self.assertEqual(im.getpixel((0,0)),(0,0,255,255))
        with self.assertRaises(ValueError):e.decode_asset_image(shpp([b])[:-1])

    def test_pup_original_and_mask(self):
        w,h=4,4
        raw=bytearray(0x350+w*h+512)
        raw[0]=1
        raw[0x10+1]=255
        raw[0x310:0x314]=b'SHPP'
        struct.pack_into('<HH',raw,0x334,w,h)
        raw[0x340:0x340+w*h]=bytes([1,2,1,2]*h)
        struct.pack_into('<H',raw,0x350+w*h+2,31)
        struct.pack_into('<H',raw,0x350+w*h+4,31<<5)
        im,meta=e.decode_asset_image(bytes(raw))
        self.assertEqual(im.getpixel((0,0)),(255,0,0,255))
        self.assertEqual(meta['images'],2)
        mask,_=e.decode_asset_image(bytes(raw),image_index=1)
        self.assertEqual(mask.getpixel((0,0)),(255,255,255,255))
        self.assertEqual(mask.getpixel((1,0)),(0,0,0,255))

    def test_fntp_atlas_glyph(self):
        glyph=struct.pack('<HBBHHbbb',65,2,1,1,0,0,0,0)
        padding=b'\xad'*5
        atlas=struct.pack('<I6H',0x40,4,1,0,0,0,0)+b'\x10\xf2'
        raw=struct.pack('<4sI6H3I',b'FNTP',32+len(glyph)+len(atlas),101,1,0,0,0,0,32,0,48)+glyph+padding+atlas
        im,meta=e.decode_asset_image(raw)
        self.assertEqual(im.size,(4,1))
        self.assertEqual(im.getpixel((3,0)),(255,255,255,255))
        glyph_image,meta=e.decode_asset_image(raw,image_index=1)
        self.assertEqual(glyph_image.size,(2,1))
        self.assertEqual(meta['glyph_code'],65)

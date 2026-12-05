"""Read-only structural audit of BIGF/FNTP font metrics and raw 4-bit planes."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
from data_archive_audit import directory, bigf

def font(data,stats):
    tag,declared,version,count,field_a,field_b,field_c,field_d,glyph_offset,unknown,tex_offset=struct.unpack_from('<4sI6H3I',data)
    assert tag==b'FNTP' and version==101
    assert glyph_offset==32 and unknown==0 and count>0
    glyph_end=glyph_offset+11*count
    assert tex_offset==(glyph_end+15)&~15
    padding=tex_offset-glyph_end
    assert data[glyph_end:tex_offset]==b'\xad'*padding
    assert declared==len(data)-padding
    glyphs=list(struct.iter_unpack('<HBBHHbbb',data[glyph_offset:glyph_end]))
    ids=[g[0] for g in glyphs]
    assert ids==sorted(set(ids))
    assert len(glyphs)==count
    image=struct.unpack_from('<I6H',data,tex_offset)
    typeword,width,height,*fields=image
    assert typeword==0x40 and width>0 and width%4==0 and height>0
    plane=data[tex_offset+16:]
    assert len(plane)==width*height//2
    # Confirm the glyph rectangles, without assuming the signed metric
    # fields' exact baseline/advance semantics.
    for code,w,h,x,y,*metrics in glyphs:
        assert w>0 and h>0 and x+w<=width and y+h<=height
    nibbles=[v for b in plane for v in (b&15,b>>4)]
    rebuilt_plane=bytes(nibbles[i]|nibbles[i+1]<<4 for i in range(0,len(nibbles),2))
    assert rebuilt_plane==plane
    glyph_bytes=b''.join(struct.pack('<HBBHHbbb',*g) for g in glyphs)
    body=struct.pack('<I6H',*image)+rebuilt_plane
    header=struct.pack('<4sI6H3I',tag,32+len(glyph_bytes)+len(body),version,len(glyphs),field_a,field_b,field_c,field_d,32,unknown,32+len(glyph_bytes)+padding)
    stats['font containers']+=1
    stats['glyph records']+=count
    stats['raw 4-bit plane bytes']+=len(plane)
    stats['atlas pixel indices']+=width*height
    stats['AD alignment bytes']+=padding
    return header+glyph_bytes+b'\xad'*padding+body,(count,width,height,declared)

def audit(blob):
    stats=Counter()
    members=[]
    for name,data in directory(blob):
        assert name.lower().endswith(b'.pfn')
        rebuilt,info=font(data,stats)
        assert rebuilt==data
        members.append((name,rebuilt))
        print(name.decode('ascii'), 'glyphs / dimensions / logical size:',info)
    result=bigf(members)
    assert result==blob
    for k,v in sorted(stats.items()):print(f'{k}: {v}')
    print('Original SHA-256:',sha256(blob).hexdigest())
    print('Rebuilt SHA-256: ',sha256(result).hexdigest())
    print('PASS: exact FNTP structure and glyph/plane bytes; native metric and palette semantics pending')

if __name__=='__main__':
    if not __debug__:raise RuntimeError('Run without -O')
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    args=p.parse_args()
    audit(args.archive.read_bytes())

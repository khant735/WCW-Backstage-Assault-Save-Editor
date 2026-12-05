"""Read-only BIGF/SHPP indexed texture verification; no image files are exported."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
from data_archive_audit import directory, bigf
from caw_portable_audit import refpack, encode

def aligned(n, a):
    return (n+a-1)//a*a

def indexed_plane(raw, width, height, bpp, stats):
    rowbytes=(width*bpp+7)//8
    stride=aligned(rowbytes,2)
    assert len(raw)==aligned(stride*height,16)
    out=bytearray()
    for y in range(height):
        row=raw[y*stride:(y+1)*stride]
        if bpp==4:
            nibbles=[v for b in row for v in (b&15,b>>4)]
            pixels, padding=nibbles[:width],nibbles[width:]
            values=pixels+padding
            out.extend(bytes(values[i]|values[i+1]<<4 for i in range(0,len(values),2)))
        else:
            pixels,padding=list(row[:width]),list(row[width:])
            out.extend(bytes(pixels+padding))
    out.extend(raw[stride*height:])
    stats['visible pixels']+=width*height
    stats['decoded plane bytes']+=len(raw)
    stats['row pad bytes']+=(stride-rowbytes)*height
    stats['plane alignment bytes']+=len(raw)-stride*height
    return bytes(out)

def shpp(data,stats):
    tag,size,count,marker=struct.unpack_from('<4sII4s',data)
    assert (tag,marker)==(b'SHPP',b'GIMX') and size==len(data) and count>0
    entries=[struct.unpack_from('<4sI',data,16+i*8) for i in range(count)]
    enddir=16+8*count
    metadata=data[enddir:entries[0][1]]
    assert metadata in (b'',b'Buy ERTS')
    stats['SHPP containers']+=1
    stats['SHPP without optional metadata']+=not metadata
    records=[]
    for i,(name,off) in enumerate(entries):
        end=entries[i+1][1] if i+1<count else len(data)
        h,w,ht,*extra=struct.unpack_from('<I6H',data,off)
        mode=h&255
        stored_size=h>>8
        assert mode in (0x40,0xc0,0xc1) and w>0 and ht>0
        assert stored_size>=16 and stored_size%16==0
        bpp=8 if mode&1 else 4
        p=off+stored_size
        colors=1<<bpp
        assert p+16+2*colors==end
        stored=data[off+16:p]
        if mode&128:
            assert stored[:2]==b'\x10\xfb'
            raw=refpack(stored)
        else:
            raw=stored
        rebuilt=indexed_plane(raw,w,ht,bpp,stats)
        assert rebuilt==raw
        if mode&128:
            encoded=encode(rebuilt)
            # Independently encode the complete decoded plane, then retain only
            # bounded post-terminator alignment bytes, not the encoded stream.
            assert stored.startswith(encoded)
            padding=stored[len(encoded):]
            assert len(padding)==(-len(encoded))%16
            stats['RefPack exact streams']+=1
            stats['compressed alignment bytes']+=len(padding)
            stats['nonzero compressed alignment blocks']+=bool(any(padding))
            stored=encoded+padding
        else:
            stored=rebuilt
        pal_header=struct.unpack_from('<I6H',data,p)
        assert pal_header==(0x23,colors,1,colors,0,0,0x00f0)
        palette=struct.unpack_from(f'<{colors}H',data,p+16)
        header=struct.pack('<I6H',((16+len(stored))<<8)|mode,w,ht,*extra)
        records.append((name,header+stored+struct.pack('<I6H',*pal_header)+struct.pack(f'<{colors}H',*palette)))
        stats[f'mode 0x{mode:02x}']+=1
        stats['image blocks']+=1
    cursor=enddir+len(metadata)
    out=bytearray()
    for name,record in records:
        out.extend(struct.pack('<4sI',name,cursor))
        cursor+=len(record)
    return struct.pack('<4sII4s',tag,cursor,count,marker)+out+metadata+b''.join(r for _,r in records)

def audit(blob):
    stats=Counter()
    rows=directory(blob)
    rebuilt=[]
    for name,stored in rows:
        assert name.lower().endswith(b'.psh')
        r=shpp(stored,stats)
        assert r==stored, f'SHPP mismatch: {name!r}'
        rebuilt.append((name,r))
    result=bigf(rebuilt)
    assert result==blob
    print('BIGF members:',len(rows))
    for k,v in sorted(stats.items()):print(f'{k}: {v}')
    print('Original SHA-256:',sha256(blob).hexdigest())
    print('Rebuilt SHA-256: ',sha256(result).hexdigest())
    print('PASS: exact PSH planes, palettes, RefPack streams and container; alignment residue preserved')
    return stats

if __name__=='__main__':
    if not __debug__: raise RuntimeError('Run without -O')
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    args=p.parse_args()
    audit(args.archive.read_bytes())

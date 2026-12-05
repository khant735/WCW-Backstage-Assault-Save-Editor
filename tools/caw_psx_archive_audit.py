"""Read-only audit for EA BIGF/PUP archive structure and RefPack round trips."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
from caw_portable_audit import refpack, encode

def check_pup(raw):
    assert len(raw) >= 0x340 + 528
    mode, a, b, c = struct.unpack_from('<4I', raw)
    assert mode in range(4) and (a,b,c) == (0,0,0)
    assert raw[0x310:0x314] == b'SHPP'
    size, count, tag = struct.unpack_from('<II4s',raw,0x314)
    assert size == len(raw)-0x310 and count == 1 and tag == b'GIMX'
    name, offset = struct.unpack_from('<4sI',raw,0x320)
    assert offset == 0x20
    meta = raw[0x328:0x330]
    assert meta == b'Buy ERTS'
    image_header = struct.unpack_from('<I6H',raw,0x330)
    w,h = image_header[1:3]
    assert w and h and image_header[0] == (w*h+16)*256+0x41
    end = 0x340+w*h
    assert end+528 == len(raw)
    palette_header = raw[end:end+16]
    assert palette_header == bytes.fromhex('2300000000010100000100000000f000')
    masks = [struct.unpack_from('<256B',raw,16+256*i) for i in range(3)]
    pix = struct.unpack_from(f'<{w*h}B',raw,0x340)
    pal = struct.unpack_from('<256H', raw,end+16)
    rebuilt = (struct.pack('<4I',mode,a,b,c) +
               b''.join(struct.pack('<256B',*m) for m in masks) +
               struct.pack('<4sII4s',b'SHPP',size,count,tag) +
               struct.pack('<4sI',name,offset) + meta +
               struct.pack('<I6H',*image_header) +
               struct.pack(f'<{w*h}B',*pix) + palette_header +
               struct.pack('<256H',*pal))
    assert rebuilt == raw
    return rebuilt, (w,h), mode

def audit(blob):
    assert blob[:4] == b'BIGF'
    logical,count,directory_end = struct.unpack_from('>III',blob,4)
    rows=[]; p=16
    for _ in range(count):
        offset,size=struct.unpack_from('>II',blob,p)
        q=blob.index(0,p+8,directory_end)
        name=blob[p+8:q]
        assert name.lower().endswith(b'.pup') and offset+size<=len(blob)
        rows.append((offset,size,name)); p=q+1
    assert p==directory_end and len({r[2] for r in rows})==count
    assert logical==directory_end+sum(size for _,size,_ in rows)
    out=bytearray(b'BIGF'+struct.pack('>III',logical,count,directory_end))
    out.extend(b''.join(struct.pack('>II',o,s)+n+b'\0' for o,s,n in rows))
    dimensions=Counter(); modes=Counter(); exact=0; failures=[]; decoded=0
    for idx,(offset,size,name) in enumerate(rows):
        pad=(-len(out))%8
        assert offset==len(out)+pad
        assert blob[len(out):offset]==bytes(pad)
        out.extend(bytes(pad))
        stored=blob[offset:offset+size]
        assert stored[:2]==b'\x10\xfb'
        raw=refpack(stored)
        reconstructed,dim,mode=check_pup(raw)
        dimensions[dim]+=1; modes[mode]+=1; decoded+=len(raw)
        encoded=encode(reconstructed)
        if encoded==stored:
            exact+=1
            out.extend(encoded)
        else:
            failures.append((name.decode('ascii'),size,len(encoded)))
            # Retaining original compressed bytes is explicitly NOT an exact re-encode.
            out.extend(stored)
        if (idx+1)%200==0:
            print(f'{idx+1}/{count} processed; {exact} exact encodes',flush=True)
    assert len(out)==len(blob) and out==blob
    print('entries',count,'logical bytes',logical,'physical bytes',len(blob),'alignment bytes',len(blob)-logical)
    print('decoded bytes',decoded,'dimensions',dict(dimensions),'modes',dict(modes))
    print('exact compressed',exact,'non-exact',len(failures))
    print('first mismatches',failures[:20])
    print('original SHA-256',sha256(blob).hexdigest())
    print('output SHA-256',sha256(out).hexdigest())
    print('independent archive reconstruction:', 'PASS' if not failures else 'NOT CERTIFIED (stored-byte fallback)')
    return not failures

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    args=p.parse_args()
    if not audit(args.archive.read_bytes()):
        raise SystemExit(1)

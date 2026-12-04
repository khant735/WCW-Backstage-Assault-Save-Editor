"""Offline candidate hashes; never installs unverified replacements."""
import argparse, ctypes, ctypes.util, io, json, zipfile
from pathlib import Path
import numpy as np
from PIL import Image
try:
    import xxhash
    def hash64(data): return xxhash.xxh3_64_hexdigest(data).upper()
except ImportError:
    lib=ctypes.CDLL(ctypes.util.find_library('xxhash') or 'libxxhash.so.0')
    lib.XXH3_64bits.argtypes=[ctypes.c_void_p,ctypes.c_size_t]
    lib.XXH3_64bits.restype=ctypes.c_uint64
    def hash64(data): return f'{lib.XXH3_64bits(data,len(data)):016X}'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--raw',action='store_true',help='Hash a headerless 512x240 little-endian native word buffer exactly')
    a=p.parse_args()
    assert hash64(b'')=='2D06800538D394C2'
    records=[]
    if a.raw:
        raw=a.source.read_bytes()
        if len(raw)!=512*240*2: p.error('raw buffer must contain exactly 245760 bytes')
        records.append(dict(source=a.source.name,hash=hash64(raw),status='exact_buffer_hash_not_runtime_verified'))
    else:
        with zipfile.ZipFile(a.source) as z:
            for name in sorted(z.namelist()):
                if '/LOADSCRN.BIG/' not in name or not name.lower().endswith('.png'): continue
                with Image.open(io.BytesIO(z.read(name))) as im:
                    if im.size!=(512,240): raise ValueError(name)
                    rgb=np.asarray(im.convert('RGB'),dtype=np.uint16)
                q=(rgb*31+127)//255
                if not np.array_equal(q*255//31,rgb): raise ValueError('Not original RGB555 conversion: '+name)
                words=q[:,:,0]|(q[:,:,1]<<5)|(q[:,:,2]<<10)
                hashes={str(bit):hash64((words|(bit<<15)).astype('<u2').tobytes()) for bit in (0,1)}
                records.append(dict(source=name,status='unverified_uniform_bit15_candidates',hashes=hashes))
    if not records: p.error('no matching assets')
    a.output.write_text(json.dumps(records,indent=2)+'\n',encoding='utf-8')
    print(len(records),'records')
if __name__=='__main__': main()
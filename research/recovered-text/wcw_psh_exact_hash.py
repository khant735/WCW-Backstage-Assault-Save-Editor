"""Hash original direct-colour SHPP images without discarding bit 15."""
import argparse, json, struct
from pathlib import Path
from wcw_texture_hash import hash64

def images(data):
    if len(data)<16 or data[:4]!=b'SHPP': raise ValueError('not SHPP')
    count=struct.unpack_from('<I',data,8)[0]
    if count>(len(data)-16)//8: raise ValueError('invalid directory count')
    for i in range(count):
        q=struct.unpack_from('<I',data,20+8*i)[0]
        if q<16+8*count or q+16>len(data): raise ValueError('invalid image offset')
        tag,w,h=struct.unpack_from('<IHH',data,q)
        if tag&255!=66 or (w,h)!=(512,240): continue
        end=q+(tag>>8)
        stop=q+16+w*h*2
        if stop>len(data) or end<stop or end>len(data): raise ValueError('truncated image')
        raw=data[q+16:stop]
        yield dict(image=i,width=w,height=h,hash=hash64(raw),bit15_set=sum(bool(b&128) for b in raw[1::2]),status='exact_psh_hash_not_runtime_verified')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
    files=[a.source] if a.source.is_file() else sorted(x for x in a.source.rglob('*') if x.is_file() and x.suffix.lower()=='.psh')
    records=[dict(source=str(f),**r) for f in files for r in images(f.read_bytes())]
    if not records: p.error('no matching direct-colour PSH images')
    a.output.write_text(json.dumps(records,indent=2)+'\n');print(len(records),'images hashed')
if __name__=='__main__': main()
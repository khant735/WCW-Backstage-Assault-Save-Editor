"""Read-only structural round-trip audit of DATA.BIG; motion bitstreams remain opaque."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct

def unpack(fmt, data, pos=0):
    return struct.unpack_from(fmt, data, pos)

def pack(fmt, *values):
    return struct.pack(fmt, *values)

def words(data, fmt):
    size = struct.calcsize(fmt)
    assert len(data) % size == 0
    return b''.join(pack(fmt, *v) for v in struct.iter_unpack(fmt, data))

def directory(blob):
    assert blob[:4] == b'BIGF'
    logical, count, end = unpack('>III', blob, 4)
    rows = []
    pos = 16
    cursor = end
    for _ in range(count):
        offset, size = unpack('>II', blob, pos)
        stop = blob.index(0, pos+8, end)
        name = blob[pos+8:stop]
        assert offset == (cursor+3)&~3 and offset+size <= len(blob)
        assert blob[cursor:offset] == bytes(offset-cursor)
        rows.append((name, blob[offset:offset+size]))
        cursor = offset+size
        pos = stop+1
    assert pos == end and cursor == len(blob)
    assert logical == end+sum(len(d) for _,d in rows)
    return rows

def bigf(rows):
    end = 16+sum(9+len(n) for n,d in rows)
    cursor = end
    names = bytearray()
    payload = bytearray()
    for name, data in rows:
        pad = (-cursor)%4
        payload.extend(bytes(pad))
        cursor += pad
        names.extend(pack('>II',cursor,len(data))+name+b'\0')
        payload.extend(data)
        cursor += len(data)
    return b'BIGF'+pack('>III',end+sum(len(d) for _,d in rows),len(rows),end)+names+payload

def track_data(data, start, end, offsets, sentinel, stats):
    active = [o for o in offsets if o != sentinel]
    assert start <= end <= len(data)
    assert active == sorted(active) and all(start <= o <= end for o in active)
    bounds = sorted(set([start,end]+active))
    stats['opaque packed stream bytes'] += end-start
    stats['sentinel descriptors'] += len(offsets)-len(active)
    return b''.join(data[a:b] for a,b in zip(bounds,bounds[1:]))

def motion(data, stats):
    if not data:
        stats['empty motion'] += 1
        return b''
    a,b,c,d = unpack('<4B',data)
    assert (a,c)==(4,0x50)
    stats[f'motion signature {data[:4].hex()}'] += 1
    if (b,d)==(0,255):
        head = unpack('<4B3H',data)
        count,end = head[4:6]
        assert count==59
        start=10+count*10
        desc=list(struct.iter_unpack('<5H',data[10:start]))
        streams=track_data(data,start,end,[v[4] for v in desc],65535,stats)
        assert data[end:]==b'\xcd\xcd'
        return pack('<4B3H',*head)+b''.join(pack('<5H',*v) for v in desc)+streams+b'\xcd\xcd'
    assert b in (5,6) and d in (1,2)
    h=unpack('<4B6H',data)
    end,count,events,frames=h[6:10]
    start=16+count*8
    desc=list(struct.iter_unpack('<HBBI',data[16:start]))
    assert len(desc)==count
    streams=track_data(data,start,end,[v[0] for v in desc],0,stats)
    event_end=end+events*8
    assert event_end<=len(data)
    event_table=words(data[end:event_end],'<4H')
    tail=data[event_end:]
    if d==1:
        assert tail in (b'',b'\xcd\xcd')
    else:
        stats['opaque mode-2 suffix bytes']+=len(tail)
    stats['8-byte event-like rows']+=events
    stats[f'common descriptors count {count}']+=1
    return pack('<4B6H',*h)+b''.join(pack('<HBBI',*v) for v in desc)+streams+event_table+tail

def cat(data,stats):
    count,=unpack('<I',data)
    start=4+count*4
    offsets=unpack(f'<{count}I',data,4)
    records=[]
    ids=[]
    pos=start
    for offset in offsets:
        assert start+offset==pos
        ident,size=unpack('<II',data,pos)
        assert pos+8+size<=len(data)
        payload=motion(data[pos+8:pos+8+size],stats)
        assert len(payload)==size
        records.append(pack('<II',ident,len(payload))+payload)
        ids.append(ident)
        pos+=8+size
        stats['motion records']+=1
        stats['motion payload bytes']+=size
    assert pos==len(data) and len(set(ids))==count
    out=bytearray(pack('<I',count))
    pos=0
    for r in records:
        out.extend(pack('<I',pos))
        pos+=len(r)
    return bytes(out)+b''.join(records),ids

def mdef(data,cats,stats):
    assert data[:4]==b'MDEF'
    count,=unpack('<I',data,4)
    pos=8+count*4
    offsets=unpack(f'<{count}I',data,8)
    records=[]
    seen=set()
    for offset in offsets:
        assert pos==offset
        name,n,first=unpack('<8sHH',data,pos)
        key=name.rstrip(b'\0').lower()
        assert key not in seen and key in cats
        seen.add(key)
        ids=unpack(f'<{n}H',data,pos+12)
        assert len(set((first,)+ids))==n+1
        assert set((first,)+ids)==set(cats[key])
        stats['MDEF matching CAT ID sets']+=1
        stats['MDEF matching CAT order']+=list((first,)+ids)==cats[key]
        record=pack('<8sHH',name,n,first)+pack(f'<{n}H',*ids)
        pad=(-len(record))%4
        assert data[pos+len(record):pos+len(record)+pad]==b'\xcd'*pad
        records.append(record+b'\xcd'*pad)
        pos+=len(records[-1])
    assert pos==len(data)
    out=bytearray(b'MDEF'+pack('<I',count))
    pos=8+4*count
    for r in records:
        out.extend(pack('<I',pos))
        pos+=len(r)
    return bytes(out)+b''.join(records)

def string_segments(data,refs):
    assert refs==sorted(set(refs)) and refs[0]==0 and refs[-1]<len(data)
    out=bytearray()
    rebuilt_refs=[]
    for a,b in zip(refs,refs[1:]+[len(data)]):
        rebuilt_refs.append(len(out))
        stop=data.index(0,a,b)
        out.extend(data[a:stop]+b'\0'+data[stop+1:b])
    return bytes(out),rebuilt_refs

def kchr(data,stats):
    assert data[:4]==b'KCHR'
    count,stride=unpack('<II',data,4)
    assert (count,stride)==(64,508)
    pos=12+count*stride
    size,=unpack('<I',data,pos)
    first=data[pos+4:pos+4+size]
    rows=[data[i:i+stride] for i in range(12,pos,stride)]
    refs=[v for row in rows for v in unpack('<4I',row)]
    rebuilt,newrefs=string_segments(first,refs)
    out=bytearray(b'KCHR'+pack('<II',count,stride))
    for i,row in enumerate(rows):
        out.extend(pack('<4I',*newrefs[4*i:4*i+4])+row[16:])
    out.extend(pack('<I',len(rebuilt))+rebuilt)
    stats['KCHR wrestler rows']=count
    stats['KCHR first-table references']=len(refs)
    pos+=4+size
    count,=unpack('<I',data,pos)
    start=pos+4
    end=start+count*28
    rows=[data[i:i+28] for i in range(start,end,28)]
    refs=[v for row in rows for v in unpack('<2I',row)]
    size,=unpack('<I',data,end)
    assert end+4+size==len(data)
    rebuilt,newrefs=string_segments(data[end+4:],refs)
    out.extend(pack('<I',count))
    for i,row in enumerate(rows):
        out.extend(pack('<2I',*newrefs[2*i:2*i+2])+row[8:])
    out.extend(pack('<I',len(rebuilt))+rebuilt)
    stats['KCHR second-table rows']=count
    stats['KCHR second-table references']=len(refs)
    return bytes(out)

def credits(data,stats):
    count,=unpack('<I',data)
    offsets=unpack(f'<{count}I',data,4)
    pos=4+4*count
    strings=[]
    for offset in offsets:
        assert offset==pos
        end=data.index(0,pos)
        strings.append(data[pos:end]+b'\0')
        pos=end+1
    assert pos==len(data)
    out=bytearray(pack('<I',count))
    pos=4+4*count
    for s in strings:
        out.extend(pack('<I',pos))
        pos+=len(s)
    stats['credits strings']=count
    return bytes(out)+b''.join(strings)

def psh(data,stats):
    tag,size,count,marker=unpack('<4sII4s',data)
    assert tag==b'SHPP' and size==len(data) and count==3
    rows=[unpack('<4sI',data,16+i*8) for i in range(count)]
    metadata=data[16+count*8:48]
    out=bytearray(pack('<4sII4s',tag,size,count,marker))
    for i,(name,offset) in enumerate(rows):
        assert offset==48+i*192
        out.extend(pack('<4sI',name,offset))
    out.extend(metadata)
    for _,offset in rows:
        block=data[offset:offset+192]
        h=unpack('<I6H',block)
        assert h[:3]==(0x9040,16,16)
        pixels=[v for x in block[16:144] for v in (x&15,x>>4)]
        palette_header=words(block[144:160],'<4I')
        palette=words(block[160:],'<H')
        out.extend(pack('<I6H',*h)+bytes(pixels[i]|pixels[i+1]<<4 for i in range(0,len(pixels),2))+palette_header+palette)
        stats['PSH 4-bit images']+=1
    return bytes(out)

def audit(blob):
    stats=Counter()
    rows=directory(blob)
    cats={}
    rebuilt={}
    for name,data in rows:
        if name.lower().endswith(b'.cat'):
            key=name[:-4].lower()
            assert key not in cats
            rebuilt[name],cats[key]=cat(data,stats)
    all_ids=set(i for v in cats.values() for i in v)
    stats['CAT files']=len(cats)
    stats['distinct motion IDs']=len(all_ids)
    for name,data in rows:
        if name in rebuilt: continue
        if name==b'motdefs.bin': result=mdef(data,cats,stats)
        elif name==b'wrestler.pch': result=kchr(data,stats)
        elif name==b'credits.psx': result=credits(data,stats)
        elif name==b'wcwicons.psh': result=psh(data,stats)
        else: raise ValueError(f'Unrecognized member {name!r}')
        rebuilt[name]=result
    for name,data in rows:
        assert rebuilt[name]==data, f'Member mismatch: {name!r}'
    result=bigf([(name,rebuilt[name]) for name,_ in rows])
    assert result==blob
    print('BIGF members:',len(rows),'physical bytes:',len(blob))
    print('Motion ID range:',min(all_ids),max(all_ids),'missing within range:',sorted(set(range(min(all_ids),max(all_ids)+1))-all_ids))
    for k,v in sorted(stats.items()): print(f'{k}: {v}')
    print('Original SHA-256:',sha256(blob).hexdigest())
    print('Rebuilt SHA-256:',sha256(result).hexdigest())
    print('PASS: exact structural reconstruction; packed motion coding and opaque KCHR fields NOT decoded')
    return stats

if __name__=='__main__':
    if not __debug__: raise RuntimeError('Run without -O to enable validation')
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    args=parser.parse_args()
    audit(args.archive.read_bytes())

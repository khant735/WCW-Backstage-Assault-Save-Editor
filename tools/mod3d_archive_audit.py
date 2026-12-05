"""Read-only MOD3D.BIG validation; no model or texture files are emitted."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
from data_archive_audit import directory, bigf, unpack, pack, words
from fe_psh_archive_audit import shpp

HEADER = '<6H11I'


def v3o(data, stats):
    h = unpack(HEADER, data)
    sig,g,nt,nq,nv,nl,gd,v,norm,idx,t1,t2,q1,q2,z,links,tail = h
    assert (sig,g,gd,v,z)==(0x7130,26,56,368,0)
    groups=list(struct.iter_unpack('<III',data[gd:v]))
    assert len(groups)==g and sum(r[0] for r in groups)==nv
    assert groups[0][1:]==(v,norm)
    assert v<=norm<=idx and (norm-v)%8==0 and idx-norm==(norm-v)//8*12
    for (cnt,ov,on),(_,ev,en) in zip(groups,groups[1:]+[(0,norm,idx)]):
        assert v<=ov<=ev<=norm and norm<=on<=en<=idx
        assert (ev-ov)%8==0 and en-on==(ev-ov)//8*12
        assert cnt<=(ev-ov)//8
    endidx=q1 if nq else t1
    assert endidx>=idx and (endidx-idx)%8==0
    extra=(endidx-idx)//8-nt-nq
    assert extra>=0
    indices=list(struct.iter_unpack('<4H',data[idx:endidx]))
    for i,row in enumerate(indices[:nt+nq]):
        assert all(x%4==0 and x//4<nv for x in row[:4 if i<nq else 3])
    for row in indices[nt+nq:]:
        assert row[3]==0xCDCD and all(x<nv for x in row[:3])
    if nq:
        assert q2-q1==t1-q2==52*nq
        assert data[q1:q2]==data[q2:t1]
    else:
        assert q1==q2==0
    endtri=links if nl else tail
    assert t2-t1==endtri-t2==40*(nt+extra)
    assert data[t1:t2]==data[t2:endtri]
    if nl:
        assert tail-links==8*nl
    else:
        assert links==0
    assert len(data)-tail==160 and endtri<=tail
    stats['standalone models']+=1
    stats['standalone models with quads']+=bool(nq)
    stats['logical vertices']+=nv
    stats['physical vertex slots']+=(norm-v)//8
    stats['primary triangles']+=nt
    stats['secondary triangles']+=extra
    stats['quads']+=nq
    stats['link rows']+=nl
    stats['identical packet array pairs (triangle)']+=1
    stats['identical packet array pairs (quad)']+=bool(nq)
    # Repack known envelope and index fields only. No interpretation/export of
    # original mesh assets; geometry, packet words and unknown tail stay opaque.
    return pack(HEADER,*h)+words(data[gd:v],'<III')+data[v:idx]+words(data[idx:endidx],'<4H')+data[endidx:]


def bse(data, stats):
    tag,count,zero,start=unpack('<4I',data)
    assert (tag,zero,start)==(0xBA,0,16)
    end=start+count*12
    rows=list(struct.iter_unpack('<III',data[start:end]))
    offsets=[r[2] for r in rows]+[len(data)]
    assert offsets[0]==end and all(a<b for a,b in zip(offsets,offsets[1:]))
    chunks=[]
    for (ident,reserved,off),limit in zip(rows,offsets[1:]):
        assert reserved==0 and limit-off>=56
        record=data[off:limit]
        h=unpack(HEADER,record)
        assert h[0] in (0x7132,0x7133) and h[1]==1 and h[6]==56
        stats[f'arena records 0x{h[0]:04x}']+=1
        # There is no validated arena geometry codec; preserve the body.
        chunks.append((ident,pack(HEADER,*h)+record[56:]))
    cursor=end
    table=bytearray()
    for ident,record in chunks:
        table.extend(pack('<III',ident,0,cursor))
        cursor+=len(record)
    stats['arena containers']+=1
    return pack('<4I',tag,count,0,start)+table+b''.join(r for _,r in chunks)


def scc(data,stats):
    assert len(data)>=32 and (len(data)-32)%16==0
    assert unpack('<I',data)[0]==0x11234
    rows=list(struct.iter_unpack('<4I',data[32:]))
    assert len({r[0] for r in rows})==len(rows)
    stats['SCC occurrences']+=1
    stats['SCC 16-byte rows']+=len(rows)
    return words(data[:32],'<8I')+words(data[32:],'<4I')


def audit(blob):
    stats=Counter()
    rows=directory(blob)
    rebuilt=[]
    for name,data in rows:
        suffix=name.lower().rsplit(b'.',1)[-1]
        handler={b'psh':shpp,b'v3o':v3o,b'bse':bse,b'scc':scc}[suffix]
        r=handler(data,stats)
        assert r==data, f'member mismatch: {name!r}'
        rebuilt.append((name,r))
    result=bigf(rebuilt)
    assert result==blob
    print('BIGF members:',len(rows))
    print('Duplicate filename occurrences:',len(rows)-len({n for n,_ in rows}))
    for k,v in sorted(stats.items()):
        print(f'{k}: {v}')
    print('Original SHA-256:',sha256(blob).hexdigest())
    print('Verified SHA-256:',sha256(result).hexdigest())
    print('PASS: exact structural verification and SHPP/RefPack; model/arena bodies and SCC field meanings remain partial.')
    return stats


if __name__=='__main__':
    if not __debug__: raise RuntimeError('Run without -O')
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    audit(p.parse_args().archive.read_bytes())

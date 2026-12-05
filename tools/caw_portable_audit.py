import sys,struct,collections,hashlib
"""Strict EA archive and RefPack reference reader; no guessed dispatch entries."""
from pathlib import Path

def refpack(data, limit=128*1024*1024):
    if len(data)<5 or data[:2] not in (b'\x10\xfb',b'\x11\xfb'): raise ValueError('Unsupported RefPack header')
    p=5 if data[0]&1 else 2
    def take(n):
        nonlocal p
        if p+n>len(data): raise ValueError('Truncated stream')
        b=data[p:p+n]; p+=n; return b
    size=int.from_bytes(take(3),'big')
    if size>limit: raise ValueError('Output limit')
    out=bytearray()
    while True:
        c=take(1)[0]; dist=count=0
        if c<128:
            b=take(1)[0]; lit=c&3; dist=((c&96)<<3)+b+1; count=((c>>2)&7)+3
        elif c<192:
            b,d=take(2); lit=b>>6; dist=((b&63)<<8)+d+1; count=(c&63)+4
        elif c<224:
            b,d,e=take(3); lit=c&3; dist=((c&16)<<12)+(b<<8)+d+1; count=((c&12)<<6)+e+5
        elif c<252: lit=((c&31)+1)*4
        else: lit=c&3
        if len(out)+lit+count>size: raise ValueError('Output overflow')
        out.extend(take(lit))
        if count:
            if dist>len(out): raise ValueError('Invalid backreference')
            for _ in range(count): out.append(out[-dist])
        if c>=252: break
    if len(out)!=size: raise ValueError('Size mismatch')
    return bytes(out)


def encode(raw):
 out=bytearray(b'\x10\xfb'+len(raw).to_bytes(3,'big')); table=collections.defaultdict(list);p=0;start=0
 def add(i):
  if i+3<=len(raw):table[raw[i:i+3]].append(i)
 def flush(n):
  nonlocal start
  while n>=4:
   k=min(112,n//4*4);out.append(224+k//4-1);out.extend(raw[start:start+k]);start+=k;n-=k
 while p<len(raw):
  best=(0,0,0)
  for q in reversed(table.get(raw[p:p+3],[])):
   d=p-q
   if d>131072:break
   cap=min(1028,len(raw)-p);n=3
   while n<cap and raw[q+n]==raw[p+n]:n+=1
   cost=2 if d<=1024 and n<=10 else 3 if d<=16384 and n<=67 else 4
   if n>=cost+1 and n-cost>best[0]-best[2]:best=(n,d,cost)
   if n==cap:break
  n,d,c=best
  if not n:add(p);p+=1;continue
  flush(p-start);lit=p-start;d-=1
  if c==2:out.extend([((d>>8)<<5)|((n-3)<<2)|lit,d&255])
  elif c==3:out.extend([128+n-4,(lit<<6)|(d>>8),d&255])
  else:out.extend([192|((d>>16)<<4)|(((n-5)>>8)<<2)|lit,(d>>8)&255,d&255,(n-5)&255])
  out.extend(raw[start:p]);
  for i in range(p,p+n):add(i)
  p+=n;start=p
 flush(p-start);out.append(252+p-start);out.extend(raw[start:p]);return bytes(out)
def walk(d,name=''):
 if d[:4]==b'BIGF':
  _,n,end=struct.unpack_from('>III',d,4);p=16
  for _ in range(n):
   o,z=struct.unpack_from('>II',d,p);q=d.index(0,p+8,end);yield from walk(d[o:o+z],name+'/'+d[p+8:q].decode('latin1'));p=q+1
 elif d[:2]==b'\x10\xfb':yield name,d

import hashlib
stats=collections.Counter()
def leaf(name,r):
 if name.lower().endswith('.pal'):
  assert len(r)==512
  stats['PAL']+=1
  return struct.pack('<256H',*struct.unpack('<256H',r))
 if name.lower().endswith('.pup'):
  assert r[0x310:0x314]==b'SHPP' and r[0]<=3
  w,h=struct.unpack_from('<HH',r,0x334);p=0x340+w*h
  assert p+16+512==len(r)
  assert struct.unpack_from('<I',r,0x314)[0]==len(r)-0x310
  header=struct.pack('<4I',*struct.unpack_from('<4I',r));masks=b''.join(bytes(list(r[i:i+256])) for i in range(16,0x310,256))
  shpp=struct.pack('<4sII4s',*struct.unpack_from('<4sII4s',r,0x310))
  directory=struct.pack('<4sI',*struct.unpack_from('<4sI',r,0x320))
  meta=r[0x328:0x330];image=struct.pack('<I6H',*struct.unpack_from('<I6H',r,0x330))
  pixels=bytes(list(r[0x340:p]));palette=struct.pack('<256H',*struct.unpack_from('<256H',r,p+16))
  stats['PUP']+=1
  return header+masks+shpp+directory+meta+image+pixels+r[p:p+16]+palette
 stats['BIN_opaque']+=1;return r

def rebuild(d,name=''):
 if d[:4]==b'BIGF':
  size,n,end=struct.unpack_from('>III',d,4);p=16;rows=[]
  for i in range(n):
   o,z=struct.unpack_from('>II',d,p);q=d.index(0,p+8,end);rows.append((o,z,d[p+8:q]));p=q+1
  out=bytearray(b'BIGF'+struct.pack('>III',size,n,end));out.extend(b''.join(struct.pack('>II',o,z)+nm+b'\0' for o,z,nm in rows));pos=len(out)
  for o,z,nm in sorted(rows):
   out.extend(d[pos:o]);v=rebuild(d[o:o+z],nm.decode('latin1'));assert len(v)==z;out.extend(v);pos=o+z
  out.extend(d[pos:]);stats['BIGF']+=1;return bytes(out)
 if d[:2]==b'\x10\xfb':
  r=refpack(d);v=leaf(name,r);assert v==r;out=encode(v);assert out==d;stats['RefPack']+=1;return out
 return leaf(name,d)

def audit(data):
    global leaf
    original=leaf; bins={}
    def collect(name,raw):
        if name.endswith('.bin'):bins[name]=raw
        return original(name,raw)
    leaf=collect
    try: assert rebuild(data)==data
    finally: leaf=original
    w=bins['wrestler.bin']; group=bins['cawgroup.bin']; color=bins['cawcolor.bin']
    records=[bins[f'cawco{i:03}.bin'] for i in range(64)]
    assert len(w)==70260 and len(group)==120 and len(color)==7144
    assert all(len(r)==984 and w[140+i*984:140+(i+1)*984]==r for i,r in enumerate(records))
    assert w[6:126]==group and w[63116:]==color
    # Cross-check all serialized costume slots against the standalone header
    # and group descriptors. Channel semantics are intentionally not asserted.
    header=bins['cawhead.bin']
    assert len(header)==20
    roster,slots,group_count,param_count,flag_count,param_bytes,stride=struct.unpack_from('<6BH',header)
    assert header[8:]==bytes(12)
    assert (roster,slots,group_count,param_count,flag_count)==(64,4,40,51,2)
    assert param_bytes==4*param_count and stride==group_count+param_bytes+flag_count
    assert len(records)==roster and all(len(r)==slots*stride for r in records)
    assert w[4:6]==bytes((slots,group_count))
    assert struct.unpack_from('<III',w,128)==(roster,param_count,flag_count)
    descriptors=list(struct.iter_unpack('3B',group))
    assert len(descriptors)==group_count
    assert sum(n for _,n,_ in descriptors)==param_count
    assert sum(flag for _,_,flag in descriptors)==flag_count
    assert len(color)==sum(count*n*4 for count,n,_ in descriptors)
    sentinel_count=0
    structured=[]
    for r in records:
        rebuilt_slots=[]
        for i in range(slots):
            raw=r[i*stride:(i+1)*stride]
            selectors=raw[:group_count]
            for v,(count,_,_) in zip(selectors,descriptors):
                assert v==255 or v<count
                sentinel_count+=v==255
            params=list(struct.iter_unpack('4B',raw[group_count:group_count+param_bytes]))
            assert len(params)==param_count
            flags=raw[group_count+param_bytes:]
            assert len(flags)==flag_count
            rebuilt_slots.append(bytes(selectors)+b''.join(bytes(t) for t in params)+flags)
        structured.append(b''.join(rebuilt_slots))
    assert structured==records
    records=structured
    print(f'{roster*slots} costume slots: {group_count} selectors, {param_count} four-byte parameters, {flag_count} trailing bytes each')
    print(f'{sentinel_count} FF selectors; all other selectors in bounds; {len(color)//4} default parameter tuples')
    rebuilt=w[:6]+group+w[126:140]+b''.join(records)+color
    assert rebuilt==w
    def replace(name,raw):
        return rebuilt if name=='wrestler.bin' else original(name,raw)
    leaf=replace
    try: out=rebuild(data)
    finally: leaf=original
    assert out==data
    print('64 costume records, group and color tables matched; wrestler.bin rebuilt from standalone resources')
    print('Archive exact:',len(out),hashlib.sha256(out).hexdigest())
if __name__=='__main__':audit(open(sys.argv[1],'rb').read())

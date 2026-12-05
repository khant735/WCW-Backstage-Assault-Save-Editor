"""Read-only ISO9660 metadata, boot configuration and BIGF directory audit.

No media, executable code or original assets are exported. Hashes and
directory structure alone do not establish a semantic decoder.
"""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
import math

def check(condition, message):
    if not condition:
        raise ValueError(message)

def be32(b, i):
    return struct.unpack_from('>I', b, i)[0]

def both32(b,i):
    v = struct.unpack_from('<I',b,i)[0]
    check(v==be32(b,i+4), 'ISO dual endian word discrepancy')
    return v

class Image:
    def __init__(self,path):
        self.f=path.open('rb')
        check(path.stat().st_size%2352==0,'size not whole sectors')
        self.sectors=path.stat().st_size//2352
    def sector(self,lba):
        check(0<=lba<self.sectors,'LBA outside image')
        self.f.seek(lba*2352)
        raw=self.f.read(2352)
        check(raw[:12]==bytes([0]+[255]*10+[0]) and raw[15]==2,'not Mode 2')
        check(raw[16:20]==raw[20:24],'duplicated subheader mismatch')
        check(not raw[18]&32,'not Form 1')
        return raw[24:2072]
    def read(self,lba,size):
        return b''.join(self.sector(lba+i) for i in range((size+2047)//2048))[:size]
    def directory(self,lba,size):
        block=self.read(lba,size);i=0
        entries={}
        while i<len(block):
            n=block[i]
            if not n:i=(i//2048+1)*2048;continue
            check(n>=34 and i+n<=len(block) and i%2048+n<=2048,'directory record bounds')
            r=block[i:i+n];end=33+r[32]
            check(end<=len(r),'name bounds')
            name=r[33:end]
            if name not in (b'\0',b'\1'):
                key=name.decode('ascii').removesuffix(';1')
                check(key not in entries,'duplicate ISO name')
                check(not r[1] and not r[26] and not r[27] and not r[25]&128,'unsupported extents')
                entries[key]=(both32(r,2),both32(r,10),bool(r[25]&2))
            i+=n
        return entries
    def root(self):
        p=self.sector(16)
        check(p[:7]==b'\x01CD001\x01','PVD marker')
        r=p[156:190]
        return self.directory(both32(r,2),both32(r,10))

def bigf_summary(b):
    check(b[:4]==b'BIGF','BIGF magic')
    logical,count,end=struct.unpack_from('>III',b,4)
    check(16<=end<=logical<=len(b) and count<=(end-16)//9,'BIGF extent')
    p=16; entries=[]
    for _ in range(count):
        check(p+8<end,'directory entry header')
        off,size=struct.unpack_from('>II',b,p)
        z=b.find(b'\0',p+8,end)
        check(z>=0,'unterminated member name')
        name=b[p+8:z]
        check(all(32<=x<127 for x in name),'invalid name')
        check(end<=off<=len(b) and size<=len(b)-off,'physical member bounds')
        entries.append((off,size,name));p=z+1
    check(p==end, "directory extent mismatch")
    ordered=sorted(entries)
    prev=end; gaps=[]
    magics=Counter();ext=Counter()
    for off,size,name in ordered:
        check(off>=prev,'overlapping directory members')
        if off>prev:gaps.append((off-prev,not any(b[prev:off])))
        prev=off+size
        ext[name.rsplit(b'.',1)[-1].lower().decode('ascii') if b'.' in name else '(none)']+=1
        magics[b[off:off+4].hex()]+=1
    if prev<len(b):gaps.append((len(b)-prev,not any(b[prev:])))
    print('  logical',logical,'count',count,'directory end',end,'parsed end',p,'physical minus declared',len(b)-logical,'final member end',prev,'members exceeding declared',sum(off+size>logical for off,size,_ in entries))
    print('  extensions',dict(ext),'first4 patterns',magics.most_common(8))
    print('  gap types (length,is_zero)',Counter(gaps).most_common(15),'anonymous',sum(not x[2] for x in entries),'named',[(i,x[2].decode('ascii')) for i,x in enumerate(entries) if x[2]])

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('image',type=Path)
    a=ap.parse_args();im=Image(a.image)
    root=im.root()
    for name,(lba,size,isdir) in root.items():
        if isdir:
            children=im.directory(lba,size)
            print('SUBDIRECTORY',name,lba,size,'entries',len(children),'reported total bytes',sum(z for _,z,d in children.values() if not d))
            continue
        b=im.read(lba,size)
        print(name,lba,size,sha256(b).hexdigest())
        if name=='SYSTEM.CNF':
            s=b.decode('ascii')
            lines=s.splitlines();pairs=dict(line.split('=',1) for line in lines)
            check(len(lines)==len(pairs)==4,'unexpected boot fields')
            check(pairs['BOOT'].lower().startswith('cdrom:\\') and pairs['BOOT'][7:].removesuffix(';1') in root,'missing boot target')
            check(int(pairs['STACK'],16)==0x801ffff0,'stack mismatch')
            check(set(pairs)=={'BOOT','TCB','EVENT','STACK'},'unexpected boot key')
            for key in ('TCB','EVENT'):check(pairs[key].isdigit(),'invalid boot integer')
            rebuilt=('\r\n'.join(f'{key}={pairs[key]}' for key in ('BOOT','TCB','EVENT','STACK'))+'\r\n').encode('ascii')
            check(rebuilt==b,'boot configuration round-trip differs')
            check(not any(im.sector(lba)[size:]),'nonzero boot-sector padding')
            print('  fields',pairs,'round-trip match',sha256(rebuilt).hexdigest(),'sector padding zero',True)
        if name in ('ZSOUND.BIG','ZZMUSIC.BIG','ZZSPEECH.BIG'):
            bigf_summary(b)
        if name=='ZZZZZZZZ.PAD':
            freq=Counter(b)
            entropy=-sum((c/len(b))*math.log2(c/len(b)) for c in freq.values())
            print('  distinct byte values',len(freq),'zero bytes',freq[0],'min/max histogram counts',min(freq.values()),max(freq.values()),'Shannon entropy bits/byte',entropy)
    im.f.close()
if __name__=='__main__':main()

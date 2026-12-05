"""Independent greedy RefPack encoder; verified on CAW_DATA.BIG."""
import collections

def encode(raw):
    if len(raw)>0xffffff: raise ValueError("24-bit size exceeded")
    out=bytearray(b'\x10\xfb'+len(raw).to_bytes(3,'big'))
    table=collections.defaultdict(list);p=0;start=0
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
        out.extend(raw[start:p])
        for i in range(p,p+n):add(i)
        p+=n;start=p
    flush(p-start);out.append(252+p-start);out.extend(raw[start:p]);return bytes(out)

"""Experimental EA Huffman decoder and synthetic vectors; not game-asset validated."""
def var(n):
    w=2
    while n >= (1<<(w+1))-4: w+=1
    return '0'*(w-2)+'1'+format(n-((1<<w)-4),f'0{w}b')
def vector(method=0x30):
    bits=var(2)+var(65)+var(189)+'0000'+'1'+var(0)+'1'
    bits+='0'*(-len(bits)%8)
    return bytes([method,0xfb,0,0,4,255])+int(bits,2).to_bytes(len(bits)//8,'big')
def decode(data):
    method=data[0]; p=5 if method&1 else 2
    size=int.from_bytes(data[p:p+3],'big'); esc=data[p+3]; pos=(p+4)*8
    def read(n):
        nonlocal pos
        if pos+n>len(data)*8: raise ValueError('truncated')
        v=0
        for _ in range(n): v=(v<<1)|((data[pos//8]>>(7-pos%8))&1); pos+=1
        return v
    def integer():
        w=2
        while not read(1):
            w+=1
            if w>32: raise ValueError('integer too large')
        return read(w)+(1<<w)-4
    counts=[]; slots=1
    while slots:
        n=integer(); slots=slots*2-n; counts.append(n)
        if slots<0 or len(counts)>16 or sum(counts)>256: raise ValueError('invalid tree')
    symbols=[]; d=255
    for _ in range(sum(counts)):
        n=integer()+1
        if n>256-len(symbols): raise ValueError('invalid symbol rank')
        while n:
            d=(d+1)&255
            if d not in symbols: n-=1
        symbols.append(d)
    table={}; code=0; idx=0
    for width,n in enumerate(counts,1):
        code<<=1
        for _ in range(n): table[width,code]=symbols[idx]; idx+=1; code+=1
    out=bytearray()
    while True:
        code=0
        for width in range(1,len(counts)+1):
            code=code*2+read(1)
            if (width,code) in table: break
        else: raise ValueError('invalid code')
        d=table[width,code]
        if d==esc:
            n=integer()
            if not n:
                if read(1): break
                d=read(8); n=1
            else:
                if not out: raise ValueError('repeat before output')
                d=out[-1]
        else: n=1
        if len(out)+n>size: raise ValueError('output overflow')
        out.extend(bytes([d])*n)
    if len(out)!=size: raise ValueError('size mismatch')
    x=y=0
    for i,d in enumerate(out):
        x=(x+d)&255; y=(y+x)&255
        if method&0xfe==0x32: out[i]=x
        if method&0xfe==0x34: out[i]=y
    return bytes(out)
if __name__=='__main__':
    for m,expected in [(0x30,'41414141'),(0x32,'4182c304'),(0x34,'41c3868a')]:
        v=vector(m); result=decode(v); assert result.hex()==expected,(result.hex(),expected)
        print(v.hex(' '),'->',result.hex(' '))
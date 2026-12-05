import caw_leaf_audit as m
import hashlib,sys

def audit(data):
    original=m.leaf; bins={}
    def collect(name,raw):
        if name.endswith('.bin'):bins[name]=raw
        return original(name,raw)
    m.leaf=collect
    try: assert m.rebuild(data)==data
    finally: m.leaf=original
    w=bins['wrestler.bin']; group=bins['cawgroup.bin']; color=bins['cawcolor.bin']
    records=[bins[f'cawco{i:03}.bin'] for i in range(64)]
    assert len(w)==70260 and len(group)==120 and len(color)==7144
    assert all(len(r)==984 and w[140+i*984:140+(i+1)*984]==r for i,r in enumerate(records))
    assert w[6:126]==group and w[63116:]==color
    rebuilt=w[:6]+group+w[126:140]+b''.join(records)+color
    assert rebuilt==w
    def replace(name,raw):
        return rebuilt if name=='wrestler.bin' else original(name,raw)
    m.leaf=replace
    try: out=m.rebuild(data)
    finally: m.leaf=original
    assert out==data
    print('64 costume records, group and color tables matched; wrestler.bin rebuilt from standalone resources')
    print('Archive exact:',len(out),hashlib.sha256(out).hexdigest())
if __name__=='__main__':audit(open(sys.argv[1],'rb').read())

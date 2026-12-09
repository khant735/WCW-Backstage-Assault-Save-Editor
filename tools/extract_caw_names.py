import csv, struct, sys
from pathlib import Path

def decode(b):
    base=0x800b1b20
    def name(p):
        p-=base
        if not 0<=p<len(b): raise ValueError('Invalid string pointer')
        return b[p:b.index(0,p)].decode('ascii')
    category=None; ordinal=0
    for off in range(0x51984,0x528b8,4):
        ptr=struct.unpack_from('<I',b,off)[0]
        if not ptr:
            category=None
            continue
        label=name(ptr)
        if category is None:
            category=label; ordinal=0
        else:
            yield category,ordinal,label,hex(off),hex(ptr)
            ordinal+=1
if __name__=='__main__':
    rows=list(decode(Path(sys.argv[1]).read_bytes()))
    with open(sys.argv[2],'w',newline='',encoding='utf-8') as f:
        w=csv.writer(f); w.writerow(['category','menu_ordinal','original_name','pointer_file_offset','string_address']); w.writerows(rows)
    print(len(rows),'entries',len(set(r[0] for r in rows)),'categories')

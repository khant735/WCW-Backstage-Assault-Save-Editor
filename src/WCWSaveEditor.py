import tkinter as tk
from PIL import Image, ImageTk
from tkinter import filedialog, messagebox, simpledialog, ttk
from pathlib import Path
from psx_gpu_inspector import open_gpu_inspector
from indexed_atlas_window import open_indexed_atlas
from disc_index import DiscIndex, export_raw, safe_component, export_game_structure
from image_preview import ImagePreview, configure_preview_window
from model_export import roster_model_path, export_preview_package
from roster_resources import RosterResources
from material_binding import MaterialAtlas, binding_profile, restore_profile
from psh_catalogue import find_psh, catalogue_groups, load_arena_map, arena_description, psh_image_names, unwrap_psh, export_psh_pngs
import csv, functools, operator, zlib, base64, sys, os, json
RESOURCE_DIR = (Path(sys._MEIPASS) if getattr(sys, 'frozen', False) else Path(__file__).resolve().parent.parent) / 'resources'
START=0x200
SIZE=16384
REGIONS=((0x200,0x280),(0x500,0x2200))
def crc16(data):
    crc=0xFBEA
    for value in data:
        crc ^= value
        for _ in range(8):
            crc=(crc>>1) ^ (0xA001 if crc&1 else 0)
    return crc

def checksums(data):
    return [(a,int.from_bytes(data[a:a+2],'little'),crc16(data[a+2:z])) for a,z in REGIONS]

def repair(data):
    out=bytearray(data)
    for a,_,crc in checksums(out):out[a:a+2]=crc.to_bytes(2,'little')
    return bytes(out)

VOLUME_CHANNELS = ((1, 'Music Volume'), (0, 'Speech Volume'), (3, 'Sound FX'), (2, 'Crowd Volume'))

def set_setting(data, index, value):
    if not 0 <= index < 4 or not 0 <= value <= 16: raise ValueError("Invalid setting")
    data[0x208+index]=value
    data[0x204+index]=value*127//16

def set_option(data, index, enabled):
    if index not in (0,1): raise ValueError("Invalid option")
    word=int.from_bytes(data[0x20C:0x210],"little")
    word=(word & ~(1<<index)) | (int(bool(enabled))<<index)
    data[0x20C:0x210]=word.to_bytes(4,"little")

def set_wrestler_locked(data, index, locked):
    if len(data)!=SIZE or not 0<=index<64: raise ValueError("Invalid wrestler ID or save")
    offset=0x280+index//8
    mask=1<<(index%8)
    data[offset]=(data[offset]&~mask)|(mask if locked else 0)

def roster():
    with open((RESOURCE_DIR / "WCW_wrestler_database.csv"),newline="",encoding="utf-8") as f:
        return [(int(r["index"]),r["name2"]) for r in csv.DictReader(f)]

def bonus_roster():
    with open((RESOURCE_DIR / "WCW_wrestler_database.csv"),newline="",encoding="utf-8") as f:
        return {int(r["index"]):(r["name2"], max(0,70-sum(int(r[f"attribute_{j}"]) for j in range(1,8)))) for r in csv.DictReader(f)}

def set_bonus(data,index,value):
    if len(data)!=SIZE or index not in range(63): raise ValueError("Invalid or protected ID")
    cap=bonus_roster()[index][1]
    if not isinstance(value,int) or not 0<=value<=cap: raise ValueError(f"Allowed range: 0–{cap}")
    data[0x439+index]=value

def costume_groups():
    groups={}
    with open((RESOURCE_DIR / "WCW_costume_unlock_table.csv"),newline="",encoding="utf-8") as f:
        for r in csv.DictReader(f):
            i=int(r["wrestler_id"])
            groups.setdefault(i,(r["name"],[]))[1].append(int(r["costume_id"]))
    return groups

def set_costume_locked(data,index,locked):
    if len(data)!=SIZE or index not in costume_groups(): raise ValueError("Unknown costume group or invalid save")
    offset=0x288+index//8
    mask=1<<(index%8)
    data[offset]=(data[offset]&~mask)|(mask if locked else 0)

ARENAS = ("Truck Arena", "Bathrooms", "Block", "Media Center", "Locker Rooms", "Loading Bay", "Parking Garage")
def unlock_arena(data,index):
    if len(data)!=SIZE or not 0<=index<7: raise ValueError("Invalid arena or save")
    data[0x292] &= ~(1<<index)

def record_info(data):
    if len(data)!=SIZE: raise ValueError("Invalid save size")
    return [(i+1, 0x504+i*0x398, int.from_bytes(data[0x534+i*0x398:0x535+i*0x398],"little",signed=True), int.from_bytes(data[0x537+i*0x398:0x538+i*0x398],"little",signed=True)) for i in range(8)]

def caw_values(data,slot):
    if len(data)!=SIZE or not 0<=slot<8: raise ValueError("Invalid CAW slot or save")
    base=0x504+slot*0x398
    word=int.from_bytes(data[base+0x16c:base+0x170],"little")
    return base, data[base+0x30], data[base+0x33], [(word>>(4*i))&15 for i in range(8)], data[base+0x31], data[base+0x170]&15

def set_caw(data,slot,attrs,points,experimental=False):
    base,ident,other,old,oldpoints,ninth=caw_values(data,slot)
    if ident==255 or other==255 or ident>=64: raise ValueError("Empty or uncertain CAW record is protected")
    limit=15 if experimental else 10
    if len(attrs)!=8 or any(type(v)!=int or not 0<=v<=limit for v in attrs): raise ValueError("Invalid attribute values")
    if type(points)!=int or not 0<=points<=70: raise ValueError("Invalid unallocated points")
    if not experimental and sum(attrs)+points>70: raise ValueError("Combined values exceed conservative 70-point limit")
    word=sum(v<<(4*i) for i,v in enumerate(attrs))
    data[base+0x16c:base+0x170]=word.to_bytes(4,"little")
    data[base+0x31]=points

def caw_names(data,slot):
    base,*_=caw_values(data,slot)
    return tuple(bytes(data[base+i:base+i+22]).split(b"\0",1)[0].decode("ascii",errors="backslashreplace") for i in (0,22))

def set_caw_names(data,slot,first,second):
    base,ident,other,*_=caw_values(data,slot)
    if ident>=64 or other==255: raise ValueError("Empty or uncertain CAW record is protected")
    encoded=[]
    for name in (first,second):
        if len(name)>21 or any(not 32<=ord(c)<=126 for c in name): raise ValueError("Use at most 21 printable ASCII characters")
        encoded.append(name.encode("ascii"))
    for i,name in zip((0,22),encoded):
        old=bytes(data[base+i:base+i+22])
        if old.split(b"\0",1)[0]==name: continue
        data[base+i:base+i+len(name)+1]=name+b"\0"

def appearance_rows(data,slot):
    base,ident,other,*_=caw_values(data,slot)
    if ident>=64 or other==255: raise ValueError("Empty or uncertain CAW record is protected")
    folder=RESOURCE_DIR
    def read(name):
        with (folder/name).open(encoding="utf-8",newline="") as f: return list(csv.DictReader(f))
    groups={int(r['candidate_group']):r for r in read('menu_groups.csv')}
    choices={(int(r['candidate_group']),int(r['menu_index'])):r['text'] for r in read('menu_choices.csv')}
    result=[]
    for r in read('group_mapping.csv'):
        g=int(r['group']); count=int(r['candidate_count']); n=int(r['parameter_count'])
        offset=base+int(r['selector_destination'],16); param=base+int(r['parameter_destination'],16)
        if not (base<=offset<base+0x398 and base<=param<=param+4*n<=base+0x398): raise ValueError('Mapping outside record')
        v=data[offset]; label=groups.get(g,{}).get('label','Unidentified')
        if g==39 and label.upper()=='BANGS': label='Fringe (Bangs)'
        choice='Special FF' if v==255 else choices.get((g,v),'Unmapped')
        result.append((g,label,offset,v,count,choice,param,tuple(bytes(data[param+4*i:param+4*i+4]).hex(' ').upper() for i in range(n))))
    return result

def appearance_choices(group,count):
    if group==0: return []
    with (RESOURCE_DIR/'menu_choices.csv').open(encoding='utf-8',newline='') as f:
        names={int(r['menu_index']):r['text'] for r in csv.DictReader(f) if int(r['candidate_group'])==group}
    return [(i, f"{i:03d} — {names.get(i, 'Unmapped (numeric only)')}") for i in range(count)]

def set_colour_parameter(data,slot,group,index,values):
    """Edit only a mapped four-byte parameter; channel labels remain experimental."""
    row=next((r for r in appearance_rows(data,slot) if r[0]==group),None)
    if row is None or group in (0,21,31) or type(index)!=int or not 0<=index<len(row[7]):
        raise ValueError("Unmapped or protected colour parameter")
    if not 0<=row[3]<row[4]:
        raise ValueError("Unmapped appearance selector")
    if len(values)!=4 or any(type(v)!=int or not 0<=v<=255 for v in values):
        raise ValueError("Four unsigned bytes required")
    offset=row[6]+index*4
    data[offset:offset+4]=bytes(values)

def set_appearance_selector(data,slot,group,value):
    rows=appearance_rows(data,slot)
    row=next((r for r in rows if r[0]==group),None)
    if row is None or type(value)!=int or not 0<=value<row[4]: raise ValueError("Invalid selector")
    if group==0: raise ValueError("Unidentified group protected")
    data[row[2]]=value

def set_appearance_with_defaults(data,slot,group,value):
    # Experimental: ordering of original defaults remains a candidate.
    rows=appearance_rows(data,slot)
    row=next((r for r in rows if r[0]==group),None)
    if row is None or group==0 or type(value)!=int or not 0<=value<row[4]:
        raise ValueError('Invalid or protected selector')
    folder=RESOURCE_DIR
    with (folder/'group_mapping.csv').open(newline='',encoding='utf-8') as f:
        groups=list(csv.DictReader(f))
    blob=(folder/'default_parameters.bin').read_bytes()
    if len(groups)!=40 or len(blob)!=sum(int(r['candidate_count'])*int(r['parameter_count'])*4 for r in groups):
        raise ValueError('Invalid default parameter database')
    cursor=0
    for r in groups:
        n=int(r['parameter_count']); count=int(r['candidate_count'])
        if int(r['group'])==group:
            if int(r['flag']): raise ValueError('Inverted appearance property protected in default mode')
            if n!=len(row[7]): raise ValueError('Parameter count mismatch')
            start=cursor+value*n*4
            params=blob[start:start+n*4]
            if len(params)!=n*4: raise ValueError('Truncated parameters')
            data[row[2]]=value
            data[row[6]:row[6]+n*4]=params
            return
        cursor+=count*n*4
    raise ValueError('Group missing')

def import_costume_preset(data,slot,wrestler,costume):
    base,ident,other,*_=caw_values(data,slot)
    if ident>=64 or other==255: raise ValueError("Empty or uncertain CAW record is protected")
    if type(wrestler)!=int or type(costume)!=int or not 0<=wrestler<64 or not 0<=costume<4: raise ValueError("Invalid preset")
    folder=RESOURCE_DIR
    blob=(folder/'costume_presets.bin').read_bytes()
    if len(blob)!=64*984: raise ValueError("Invalid preset database")
    start=wrestler*984+costume*246; src=blob[start:start+246]
    with (folder/'group_mapping.csv').open(newline='',encoding='utf-8') as f: groups=list(csv.DictReader(f))
    if len(groups)!=40: raise ValueError("Invalid group database")
    out=bytearray(data[base:base+0x398]); cursor=40
    special={bytes.fromhex(v) for v in ('94101000','2952d680','05170400')}
    for i,r in enumerate(groups):
        dest=int(r['selector_destination'],16); param=int(r['parameter_destination'],16); n=int(r['parameter_count']); v=src[i]
        if not 0x171<=dest<=0x199 or not 0x1a0<=param<=param+4*n<=0x38c or not 0<=n<=3: raise ValueError("Invalid mapping")
        if v!=255 and v>=int(r['candidate_count']): raise ValueError("Preset selector outside range")
        out[dest]=0 if v==255 else v
        for j in range(n):
            value=src[cursor:cursor+4]; cursor+=4
            out[param+4*j:param+4*j+4]=bytes(4) if value in special else value
    if cursor!=244: raise ValueError("Invalid parameter count")
    out[0x192]=out[0x194]=10
    for r in groups:
        if int(r['flag']):
            dest=int(r['selector_destination'],16)
            if dest in (0x192,0x194): out[dest]=(10-src[cursor])&255
            cursor+=1
    if cursor!=246: raise ValueError("Invalid trailing fields")
    data[base:base+0x398]=out

def copy_appearance_groups(data,slot,source,groups,parameters=True):
    """Atomic selective transfer from a snapshot of another mapped CAW record."""
    target={r[0]:r for r in appearance_rows(data,slot)}
    origin={r[0]:r for r in appearance_rows(source[0],source[1])}
    staged=bytearray(data)
    for g in set(groups):
        if g not in target or g not in origin or g in (0,21,31):
            raise ValueError("Protected or unmapped group")
        t,s=target[g],origin[g]
        if not 0<=s[3]<t[4] or len(t[7])!=len(s[7]):
            raise ValueError(f"Invalid source selector or parameter count: {t[1]}")
        staged[t[2]]=s[3]
        if parameters:
            raw=b"".join(bytes.fromhex(v) for v in s[7])
            staged[t[6]:t[6]+len(raw)]=raw
    data[:]=staged

def moveset_base(data,slot):
    base,ident,other,*_=caw_values(data,slot)
    if ident>=64 or other==255: raise ValueError("Empty or uncertain CAW record is protected")
    return base+0x36

def get_moveset(data,slot):
    start=moveset_base(data,slot)
    return bytes(data[start:start+310])

def set_moveset(data,slot,payload):
    start=moveset_base(data,slot)
    if not isinstance(payload,(bytes,bytearray)) or len(payload) not in (308,310): raise ValueError("Expected 308 or 310 bytes")
    data[start:start+len(payload)]=payload

def import_moveset(data,slot,wrestler):
    if type(wrestler)!=int or not 0<=wrestler<64: raise ValueError("Invalid wrestler ID")
    blob=(RESOURCE_DIR / 'moveset_presets.bin').read_bytes()
    if len(blob)!=64*310: raise ValueError("Invalid move-set database")
    set_moveset(data,slot,blob[wrestler*310:(wrestler+1)*310])

def editable(i):
    return START<=i<0x2200 and i not in (0x200,0x201,0x500,0x501)

NAME=b'BASLUS-01274WCWBSA'
def load(path):
    b=Path(path).read_bytes()
    if len(b)==SIZE and b[:2]==b'SC': return b
    if len(b)!=131072 or b[:2]!=b'MC': raise ValueError('Unsupported save format')
    def frame(i):
        d=b[i*128:(i+1)*128]
        if functools.reduce(operator.xor,d)!=0: raise ValueError('Invalid directory checksum')
        return d
    for i in range(1,16):
        d=frame(i)
        if d[0]==0x51 and d[10:30].rstrip(b'\0')==NAME:
            j=int.from_bytes(d[8:10],'little')+1
            if int.from_bytes(d[4:8],'little')!=SIZE or not 1<=j<=15 or j==i or frame(j)[0]!=0x53: raise ValueError('Invalid block chain')
            out=b[i*8192:(i+1)*8192]+b[j*8192:(j+1)*8192]
            if out[:2]!=b'SC': raise ValueError('Invalid save header')
            return out
    raise ValueError('No WCW save found')
def diff(a,b):
    return [(f'0x{i:04X}',f'{x:02X}',f'{y:02X}',f'{x^y:08b}') for i,(x,y) in enumerate(zip(a,b)) if x!=y]

KNOWN_ASSET_LBAS = {
    'CAW_DATA.BIG':134738, 'CAW_PSX.BIG':134801,
    'COSTUMES.BIG':136008, 'DATA.BIG':138670,
    'FE_MAIN.BIG':143844, 'FE_ONCE.BIG':144023,
    'FE_PINUP.BIG':144195, 'FE_SEC.BIG':144913,
    'FILESYS.BIG':145199, 'FLUFF.OVR':145200,
    'FONTS.BIG':145396, 'GAME.OVR':145403,
    'HUD.BIG':145600, 'LOADSCRN.BIG':145640,
    'MOD3D.BIG':148761, 'N64VS.BIG':153727,
    'POPUP.BIG':153746, 'SLUS_012.74':153752,
    'ZSOUND.BIG':154275, 'ZZMUSIC.BIG':164760,
    'ZZSPEECH.BIG':186785,
}

def decode_refpack(b):
    # Recovered from WCW_CAW_RefPack_Stage74.zip/refpack.py.
    if b[:2] not in (b'\x10\xfb',b'\x11\xfb'): raise ValueError('unsupported header')
    start=5 if b[0]&1 else 2
    if len(b)<start+3:raise ValueError('truncated header')
    size=int.from_bytes(b[start:start+3],'big'); p=start+3; out=bytearray()
    def take(n):
        nonlocal p
        if p+n>len(b): raise ValueError('truncated')
        v=b[p:p+n];p+=n;return v
    while True:
        c=take(1)[0]; length=dist=0
        if c<0x80:
            d=take(1)[0]; lit=c&3; length=((c&0x1c)>>2)+3; dist=((c&0x60)<<3)+d+1
        elif c<0xc0:
            d,e=take(2);lit=d>>6;length=(c&63)+4;dist=((d&63)<<8)+e+1
        elif c<0xe0:
            d,e,f=take(3);lit=c&3;length=((c&12)<<6)+f+5;dist=((c&16)<<12)+(d<<8)+e+1
        elif c<0xfc: lit=((c&31)<<2)+4
        else:
            out.extend(take(c&3));break
        out.extend(take(lit))
        if length and dist>len(out): raise ValueError('invalid backreference')
        for _ in range(length): out.append(out[-dist])
        if len(out)>size: raise ValueError('output overflow')
    if len(out)!=size: raise ValueError(f'size {len(out)} != {size}')
    return bytes(out),p

def decode_huffman(data):
    method=data[0]; p=5 if method&1 else 2
    if len(data)<p+4:raise ValueError('truncated Huffman header')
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

def decode_bpe(data):
    p=5 if data[0]==0x47 else 2
    if len(data)<p+5:raise ValueError('truncated BPE header')
    size=int.from_bytes(data[p:p+3],'big');esc,count=data[p+3:p+5];p+=5
    pairs={};out=bytearray()
    for _ in range(count):
        if p+3>len(data):raise ValueError('truncated dictionary')
        s,a,b=data[p:p+3];p+=3
        if s==esc or s in pairs:raise ValueError('conflicting dictionary entry')
        pairs[s]=(a,b)
    def emit(s):
        if len(out)>=size:raise ValueError('output overflow')
        out.append(s)
    def expand(s,active):
        if s==esc:raise ValueError('control symbol in dictionary')
        if s not in pairs:emit(s);return
        if s in active:raise ValueError('circular dictionary')
        a,b=pairs[s];active.add(s)
        expand(a,active);expand(b,active);active.remove(s)
    while p<len(data):
        s=data[p];p+=1
        if s==esc:
            if p==len(data):raise ValueError('truncated escape')
            s=data[p];p+=1
            if s==0:
                if len(out)!=size:raise ValueError('size mismatch')
                return bytes(out)
            emit(s)
        else:expand(s,set())
    raise ValueError('missing terminator')

def decode_rle(data):
    p=4 if data[1]==0x31 else 5
    if len(data)<p:raise ValueError('truncated header')
    size=int.from_bytes(data[2:p],'big');out=bytearray();repeat=0
    def take(n):
        nonlocal p
        if p+n>len(data):raise ValueError('truncated input')
        v=data[p:p+n];p+=n;return v
    while len(out)<size:
        cmd=take(1)[0];kind,n=cmd>>6,cmd&63
        if not n or n>size-len(out):raise ValueError('invalid count')
        if kind==0:out.extend(take(n))
        elif kind in (1,2):
            if kind==1:repeat=take(1)[0]
            out.extend(bytes([repeat])*n)
        else:
            first=take(1)[0];out.append(first)
            for i in range(n-1):
                if i%2==0:packed=take(1)[0]
                out.append((first&240)|(packed&15 if i%2 else packed>>4))
    return bytes(out)

def decode_dxt_candidate(data):
    import struct
    if len(data)<8:raise ValueError('Truncated DXT header')
    size=int.from_bytes(data[2:5],'big');width=int.from_bytes(data[6:8],'big')
    if not width or width%4 or not size or size%(width*8):raise ValueError('Invalid block dimensions')
    height=size//(width*2)
    if len(data)<8+size//4:raise ValueError('Truncated blocks')
    masks=(0xf800,0x07e0,0x001f)
    def blend(a,b):
        return sum((((43690*(a&m)+21846*(b&m)) & 0xffffffff)>>16)&m for m in masks)
    out=bytearray(size);pos=8
    for y in range(0,height,4):
        for x in range(0,width,4):
            a,b,*rows=struct.unpack_from('<HH4B',data,pos);pos+=8
            p=(a,b,blend(a,b),blend(b,a)) if a>b else (a,b,sum((((a&m)+(b&m))>>1)&m for m in masks),0)
            p=tuple(((v>>11)&31)|((v>>1)&0x3e0)|((v&31)<<10) for v in p)
            for row in range(4):
                struct.pack_into('<4H',out,((y+row)*width+x)*2,*(p[(rows[row]>>(2*i))&3] for i in range(4)))
    return bytes(out)

def resource_children(data):
    """Validated structural slices; retain original container for research."""
    import struct
    if data[:4] in (b'BIGF',b'BIG4') or data[:2]==bytes.fromhex('c0fb'):
        return big_entries(data,occurrences=True)
    if len(data)>=0x550 and data[0]<=3 and data[0x310:0x314]==b'SHPP':
        w,h=struct.unpack_from('<HH',data,0x334)
        if w and h and 0x350+w*h+512==len(data):
            masks=[(f'mask_{i}.bin',0x10+i*256,256) for i in range(data[0])]
            if all(v in (0,255) for _,o,z in masks for v in data[o:o+z]):
                return [('pup_header.bin',0,16)]+masks+[('embedded.psh',0x310,len(data)-0x310)]
    if data[:4]==b'SHPP':
        if len(data)<16:raise ValueError('Truncated SHPP header')
        count=struct.unpack_from('<I',data,8)[0]
        end=16+8*count
        if not count or end>len(data):raise ValueError('Invalid SHPP directory')
        entries=[struct.unpack_from('<4sI',data,16+i*8) for i in range(count)]
        offsets=sorted(set(o for _,o in entries)|{len(data)})
        if any(o<end or o+16>len(data) for _,o in entries):raise ValueError('Invalid SHPP entry offset')
        return [(n.decode('latin1').rstrip(chr(0))+'.chunk',o,offsets[offsets.index(o)+1]-o) for n,o in entries]
    return None

def candidate_decode(data):
    sig=data[:2]
    if sig in (b'\x10\xfb',b'\x11\xfb'):
        decoded,used=decode_refpack(data)
        return decoded,{'method':'RefPack','consumed':used}
    if len(sig)==2 and sig[1]==251 and 0x30<=sig[0]<=0x35:
        return decode_huffman(data),{'method':'Huffman/delta','routing':'provisional'}
    if sig in (b'\x46\xfb',b'\x47\xfb'):
        return decode_bpe(data),{'method':'BPE','routing':'provisional'}
    if sig in (b'\x4a\xfb',b'\x4a\x31'):
        return decode_rle(data),{'method':'RLE','routing':'provisional'}
    if sig==b'\x18\xfb':
        return decode_dxt_candidate(data),{'method':'DXT-style RGB555','routing':'provisional'}
    return None


class PSXDisc:
    """Read-only raw 2352-byte PS1 data track."""
    def __init__(self, path):
        import re
        path=Path(path)
        self.start=0
        self.stride=2352
        if path.suffix.lower()=='.cue':
            current=None; mode=None; found=False
            for line in path.read_text(encoding='utf-8-sig',errors='replace').splitlines():
                m=re.match(r'\s*FILE\s+(?:"([^"]+)"|(\S+))\s+BINARY',line,re.I)
                if m:current=path.parent/(m.group(1) or m.group(2))
                m=re.match(r'\s*TRACK\s+\d+\s+(\S+)',line,re.I)
                if m:mode=m.group(1).upper()
                m=re.match(r'\s*INDEX\s+01\s+(\d+):(\d+):(\d+)',line,re.I)
                if m and current and mode in ('MODE1/2352','MODE2/2352','MODE1/2048'):
                    self.start=(int(m[1])*60+int(m[2]))*75+int(m[3])
                    self.stride=int(mode.split("/")[1]);path=current;found=True;break
            if not found:raise ValueError('No supported raw data track in CUE')
        if path.suffix.lower() not in ('.bin','.iso'):raise ValueError('Select a BIN, ISO or CUE file')
        if self.start==0:
            with path.open('rb') as f:
                f.seek(16*2048)
                if f.read(7)==b'\x01CD001\x01':self.stride=2048
        self.path=path
        self.sectors=path.stat().st_size//self.stride-self.start
        with path.open('rb') as f:
            p=self.sector(f,16)
            if p[:7]!=b'\x01CD001\x01':raise ValueError('PS1 primary volume descriptor not found')
            self.entries={}
            self.walk(f,p[156:190],'',set())
        if not any(n.rsplit('/',1)[-1]=='SLUS_012.74' for n in self.entries):
            raise ValueError('WCW Backstage Assault US executable not found')
    def sector(self,f,lba):
        if not 0<=lba<self.sectors:raise ValueError('Sector outside image')
        f.seek((self.start+lba)*self.stride);b=f.read(self.stride)
        if self.stride==2048:
            if len(b)!=2048:raise ValueError("Truncated ISO sector")
            return b
        if len(b)!=2352 or b[:12]!=b'\x00'+b'\xff'*10+b'\x00':raise ValueError('Invalid raw sector')
        if b[15]==1:return b[16:2064]
        if b[15]==2 and b[16:20]==b[20:24] and not b[18]&32:return b[24:2072]
        raise ValueError('Unsupported data sector')
    def extent(self,f,lba,size):
        if size<0 or lba+(size+2047)//2048>self.sectors:raise ValueError('Invalid extent')
        return b''.join(self.sector(f,lba+i) for i in range((size+2047)//2048))[:size]
    def walk(self,f,record,prefix,seen):
        lba=int.from_bytes(record[2:6],'little');size=int.from_bytes(record[10:14],'little')
        if lba in seen:return
        seen.add(lba)
        if size>16*1024*1024:raise ValueError('Directory too large')
        data=self.extent(f,lba,size);i=0
        while i<len(data):
            length=data[i]
            if not length:i=(i//2048+1)*2048;continue
            rec=data[i:i+length];i+=length
            if len(rec)<34 or rec[32]+33>len(rec):raise ValueError('Invalid directory record')
            name=rec[33:33+rec[32]]
            if name in (b'\x00',b'\x01'):continue
            name=name.decode('ascii',errors='replace').split(';')[0].upper()
            full=prefix+name
            if rec[25]&2:self.walk(f,rec,full+'/',seen)
            elif not rec[25]&128:self.entries[full]=(int.from_bytes(rec[2:6],'little'),int.from_bytes(rec[10:14],'little'))
    def read(self,name):
        lba,size=self.entries[name]
        with self.path.open('rb') as f:
            if name.upper().endswith('.XA') and self.stride==2352:
                # ISO length counts 2048-byte logical blocks; preserve full XA sectors.
                count=(size+2047)//2048
                if lba+count>self.sectors:raise ValueError('XA extent outside image')
                f.seek((self.start+lba)*2352)
                raw=f.read(count*2352)
                if len(raw)!=count*2352:raise ValueError('Truncated XA sectors')
                return raw
            return self.extent(f,lba,size)

def big_entries(data, occurrences=False):
    if data[:2]==bytes.fromhex('c0fb') and len(data)>=6:
        end=int.from_bytes(data[2:4],'big')+4
        count=int.from_bytes(data[4:6],'big');p=6;width=3
    elif data[:4] in (b'BIGF',b'BIG4') and len(data)>=16:
        count=int.from_bytes(data[8:12],'big')
        end=int.from_bytes(data[12:16],'big');p=16;width=4
    else:raise ValueError('Unsupported BIG signature: '+data[:16].hex(' '))
    if not p<=end<=len(data) or count>(end-p)//(2*width+1):
        raise ValueError('Invalid BIG directory bounds')
    entries={};ordered=[]
    for i in range(count):
        if p+2*width+1>end:raise ValueError('Truncated BIG directory')
        offset=int.from_bytes(data[p:p+width],'big')
        size=int.from_bytes(data[p+width:p+2*width],'big')
        q=data.find(b'\0',p+2*width,end)
        if q<0:raise ValueError('Unterminated BIG entry')
        name=data[p+2*width:q].decode('latin1')
        if (name in entries and not occurrences) or offset<end or offset+size>len(data):
            raise ValueError('Invalid or duplicate BIG entry: '+name)
        entries[name]=(offset,size);ordered.append((name,offset,size));p=q+1
    return ordered if occurrences else entries

def decode_psx_tim(data, palette=0):
    import struct
    if len(data)<8 or data[:4]!=b'\x10\0\0\0':raise ValueError('Not a TIM texture')
    flags=struct.unpack_from('<I',data,4)[0];mode=flags&7;p=8
    if mode not in (0,1,2,3):raise ValueError('Unsupported TIM pixel mode')
    def block():
        nonlocal p
        if p+12>len(data):raise ValueError('Truncated TIM block')
        size,x,y,w,h=struct.unpack_from('<I4H',data,p)
        if size<12 or p+size>len(data) or not w or not h or w*h*2>size-12:
            raise ValueError('Invalid TIM block dimensions')
        raw=data[p+12:p+12+w*h*2];p+=size
        return x,y,w,h,raw
    def rgba(v):
        return tuple(((v>>shift)&31)*255//31 for shift in (0,5,10))+(0 if v==0 else 255,)
    colors=None;clut=None;palettes=0
    if flags&8:
        x,y,w,h,raw=block();clut=(x,y,w,h)
        if mode in (0,1):
            n=16 if mode==0 else 256
            palettes=w*h//n
            if not 0<=palette<palettes:raise ValueError('Invalid CLUT palette index')
            colors=[rgba(v) for v in struct.unpack_from('<'+str(n)+'H',raw,palette*n*2)]
    x,y,w,h,raw=block()
    width=w*4 if mode==0 else w*2 if mode==1 else w if mode==2 else w*2//3
    if not width or width*h>16777216:raise ValueError('TIM image too large')
    if mode in (0,1) and colors is None:raise ValueError('Indexed TIM has no embedded CLUT')
    pixels=[]
    for row in range(h):
        line=raw[row*w*2:(row+1)*w*2]
        if mode==0:
            pixels.extend(colors[i] for v in line for i in (v&15,v>>4))
        elif mode==1:pixels.extend(colors[v] for v in line)
        elif mode==2:pixels.extend(rgba(v[0]) for v in struct.iter_unpack('<H',line))
        else:pixels.extend(tuple(line[i:i+3])+(255,) for i in range(0,width*3,3))
    im=Image.new('RGBA',(width,h));im.putdata(pixels)
    return im,dict(mode=mode,vram=(x,y,w,h),clut=clut,palettes=palettes,palette=palette)

def decode_shpp_image(data, index=0):
    """Decode the audited PS1 SHPP modes, including row and plane padding."""
    import struct
    if len(data)<16 or data[:4]!=b'SHPP':raise ValueError('Invalid SHPP header')
    size,count=struct.unpack_from('<II',data,4)
    if size!=len(data) or not 0<=index<count or 16+8*count>size:
        raise ValueError('Invalid SHPP directory')
    entries=[struct.unpack_from('<4sI',data,16+8*i) for i in range(count)]
    offsets=[o for _,o in entries]+[size]
    if offsets[0]<16+8*count or any(y-x<16 for x,y in zip(offsets,offsets[1:])):
        raise ValueError('Invalid SHPP image offsets')
    name,off=entries[index];end=offsets[index+1]
    header,w,h=struct.unpack_from('<IHH',data,off)
    mode=header&255;extent=header>>8
    if not w or not h or w*h>16777216:raise ValueError('Invalid SHPP dimensions')
    if mode==0x42:
        n=16+w*h*2
        if extent not in (0,n) or off+n>end:raise ValueError('Invalid SHPP direct-color extent')
        im=decode_raw_texture(data,w,h,w*2,off+16,16)
        palettes=0
    elif mode in (0x40,0x41,0xc0,0xc1):
        bpp=8 if mode&1 else 4
        colors=1<<bpp;p=off+extent
        if extent<16 or p+16+colors*2>end or data[p]!=0x23:
            raise ValueError('Invalid SHPP palette extent')
        fields=struct.unpack_from('<6H',data,p+4)
        if fields[:5]!=(colors,1,colors,0,0):raise ValueError('Invalid SHPP palette header')
        plane=data[off+16:p]
        if mode&128:plane,_=decode_refpack(plane)
        stride=((w*bpp+7)//8+1)//2*2
        required=stride*h
        if len(plane) not in (required,(required+7)//8*8,(required+15)//16*16):
            raise ValueError('Invalid SHPP pixel plane size')
        im=decode_raw_texture(plane+data[p+16:p+16+colors*2],w,h,stride,0,bpp,len(plane))
        palettes=1
    else:raise ValueError(f'Unsupported SHPP image mode 0x{mode:02X}')
    return im,dict(format='SHPP',mode=hex(mode),images=count,image_index=index,name=name.decode('ascii',errors='replace'),palettes=palettes)


def decode_fntp_image(data,index=0):
    """Preview verified raw font atlas indices, not an invented native CLUT."""
    import struct
    if len(data)<48:raise ValueError('Truncated FNTP header')
    tag,declared,version,count,_,_,_,_,glyph_offset,unknown,tex=struct.unpack_from('<4sI6H3I',data)
    end=glyph_offset+11*count
    if tag!=b'FNTP' or version!=101 or glyph_offset!=32 or unknown or not count or tex!=(end+15)&~15 or tex+16>len(data):
        raise ValueError('Invalid FNTP directory')
    if declared!=len(data)-(tex-end) or data[end:tex]!=b'\xad'*(tex-end):
        raise ValueError('Invalid FNTP alignment')
    mode,w,h=struct.unpack_from('<IHH',data,tex)
    if mode!=0x40 or not w or w%4 or not h or w*h>16777216 or tex+16+w*h//2!=len(data):
        raise ValueError('Invalid FNTP atlas')
    glyphs=list(struct.iter_unpack('<HBBHHbbb',data[glyph_offset:end]))
    if any(not gw or not gh or x+gw>w or y+gh>h for _,gw,gh,x,y,*_ in glyphs):
        raise ValueError('Invalid FNTP glyph rectangle')
    if not 0<=index<=count:raise ValueError('Invalid font image index')
    values=bytes(v*17 for b in data[tex+16:] for v in (b&15,b>>4))
    im=Image.frombytes('L',(w,h),values).convert('RGBA')
    meta=dict(format='FNTP',images=count+1,image_index=index,glyphs=count,palettes=0,
              note='Grayscale index preview; original runtime palette unknown')
    if index:
        code,gw,gh,x,y,*_=glyphs[index-1]
        im=im.crop((x,y,x+gw,y+gh));meta['glyph_code']=code
    return im,meta


def decode_pup_image(data,index=0):
    import struct
    original=pup_palette_image(data,None)
    count=data[0]
    if not 0<=index<=count:raise ValueError('Invalid PUP image index')
    if index:
        w,h=struct.unpack_from('<HH',data,0x334)
        mask=data[0x10+(index-1)*256:0x10+index*256]
        original=Image.frombytes('L',(w,h),bytes(mask[v] for v in data[0x340:0x340+w*h])).convert('RGBA')
    return original,dict(format='PUP',images=count+1,image_index=index,masks=count,palettes=1,
                         note='Original palette' if not index else f'Recolour mask {index}')


def decode_asset_image(data,palette=0,image_index=0):
    import io
    if data[:2] in (b'\x10\xfb',b'\x11\xfb'):data,_=decode_refpack(data)
    if len(data)>=0x550 and data[0x310:0x314]==b'SHPP':return decode_pup_image(data,image_index)
    if data.startswith(b'FNTP'):return decode_fntp_image(data,image_index)
    if data.startswith(b'SHPP'):return decode_shpp_image(data,image_index)
    if data.startswith(b'\x10\0\0\0'):return decode_psx_tim(data,palette)
    try:
        with Image.open(io.BytesIO(data)) as im:
            if im.width*im.height>16777216:raise ValueError('Image too large')
            return im.convert('RGBA'),{}
    except OSError as exc:
        raise ValueError(f'Unsupported texture signature {data[:8].hex(" ")}. Try Browse selected or Raw texture layout.') from exc

def decode_raw_texture(data,width,height,stride,offset,mode,palette_offset=0):
    import struct
    if not 1<=width<=2048 or not 1<=height<=2048:raise ValueError('Invalid dimensions')
    rowbytes=(width+1)//2 if mode==4 else width if mode==8 else width*2
    if mode not in (4,8,16) or stride<rowbytes or offset<0 or offset+(height-1)*stride+rowbytes>len(data):
        raise ValueError('Pixel layout outside source bounds')
    def color(v):
        return tuple(((v>>k)&31)*255//31 for k in (0,5,10))+(0 if v==0 else 255,)
    colors=[]
    if mode!=16:
        n=1<<mode
        if palette_offset<0 or palette_offset+n*2>len(data):raise ValueError('Palette outside source bounds')
        colors=[color(v[0]) for v in struct.iter_unpack('<H',data[palette_offset:palette_offset+n*2])]
    pixels=[]
    for y in range(height):
        row=data[offset+y*stride:offset+y*stride+rowbytes]
        if mode==4:pixels.extend([colors[i] for v in row for i in (v&15,v>>4)][:width])
        elif mode==8:pixels.extend(colors[v] for v in row)
        else:pixels.extend(color(v[0]) for v in struct.iter_unpack('<H',row))
    im=Image.new('RGBA',(width,height));im.putdata(pixels);return im

def psx_texture_window(u,v,mx,my,ox,oy):
    if any(not 0<=n<=31 for n in (mx,my,ox,oy)):raise ValueError('Window fields must be 0..31')
    return ((u&255)&~(mx*8))|((ox&mx)*8), ((v&255)&~(my*8))|((oy&my)*8)

def psx_window_preview(im,mx,my,ox,oy):
    out=Image.new('RGBA',(256,256));src=im.load();dst=out.load()
    for y in range(256):
        for x in range(256):
            u,v=psx_texture_window(x,y,mx,my,ox,oy)
            if u<im.width and v<im.height:dst[x,y]=src[u,v]
    return out

def psx_stp_words(data,palette=0):
    import struct
    im,meta=decode_psx_tim(data,palette)
    mode=meta['mode'];p=8;colors=None
    if mode not in (0,1,2):raise ValueError('STP requires RGB555')
    if meta['clut']:
        size=struct.unpack_from('<I',data,p)[0]
        if mode in (0,1):
            n=16 if mode==0 else 256
            colors=struct.unpack_from('<'+str(n)+'H',data,p+12+palette*n*2)
        p+=size
    x,y,w,h=meta['vram']
    raw=data[p+12:p+12+w*h*2]
    if mode==0:words=[colors[i] for b in raw for i in (b&15,b>>4)]
    elif mode==1:words=[colors[b] for b in raw]
    else:words=[v[0] for v in struct.iter_unpack('<H',raw)]
    return im.size,words

def psx_blend_preview(size,words,background,mode,overlay=False):
    pixels=[]
    for word in words:
        f=tuple((word>>k)&31 for k in (0,5,10))
        b=tuple(v*31//255 for v in background)
        if overlay:
            c=(255,0,255) if word&32768 else (0,0,0) if not word else tuple(v*255//31 for v in f)
        else:
            if not word:q=b
            elif not word&32768:q=f
            elif mode==0:q=tuple(x//2+y//2 for x,y in zip(b,f))
            elif mode==1:q=tuple(min(31,x+y) for x,y in zip(b,f))
            elif mode==2:q=tuple(max(0,x-y) for x,y in zip(b,f))
            else:q=tuple(min(31,x+y//4) for x,y in zip(b,f))
            c=tuple(v*255//31 for v in q)
        pixels.append(c)
    im=Image.new('RGB',size);im.putdata(pixels);return im

class PSXTextureVRAM:
    def __init__(self):
        from array import array
        self.words=array('H',[0])*(1024*512)
        self.uploads=[]
    def upload(self,x,y,w,h,words):
        if not (0<=x<1024 and 0<=y<512 and w>0 and h>0 and x+w<=1024 and y+h<=512 and len(words)==w*h):
            raise ValueError('VRAM upload outside bounds')
        from array import array
        for j in range(h):
            p=(y+j)*1024+x
            self.words[p:p+w]=array('H',words[j*w:(j+1)*w])
        self.uploads.append((x,y,w,h))
    def load_tim(self,data):
        import struct
        if data.startswith(bytes.fromhex('10fb')):data,_=decode_refpack(data)
        decode_psx_tim(data)
        flags=struct.unpack_from('<I',data,4)[0];p=8;blocks=[]
        for _ in range(2 if flags&8 else 1):
            size,x,y,w,h=struct.unpack_from('<I4H',data,p)
            if x+w>1024 or y+h>512:raise ValueError('TIM rectangle outside VRAM')
            words=struct.unpack_from('<'+str(w*h)+'H',data,p+12)
            blocks.append((x,y,w,h,words));p+=size
        for block in blocks:self.upload(*block)
    def sample(self,tpage,clut,u,v,window=(0,0,0,0)):
        u,v=psx_texture_window(u,v,*window)
        x=(tpage&15)*64;y=((tpage>>4)&1)*256+v
        depth=(tpage>>7)&3
        if depth==3:raise ValueError('Reserved texture page depth')
        divisor=(4,2,1)[depth]
        word=self.words[y*1024+((x+u//divisor)&1023)]
        if depth==2:return word
        bits=4 if depth==0 else 8
        index=(word>>((u%divisor)*bits))&((1<<bits)-1)
        cx=(clut&63)*16;cy=(clut>>6)&511
        return self.words[cy*1024+((cx+index)&1023)]
    def page(self,tpage,clut,window=(0,0,0,0)):
        pixels=[]
        for y in range(256):
            for x in range(256):
                v=self.sample(tpage,clut,x,y,window)
                pixels.append(tuple(((v>>k)&31)*255//31 for k in (0,5,10))+(0 if v==0 else 255,))
        im=Image.new('RGBA',(256,256));im.putdata(pixels);return im
    def overview(self):
        im=Image.new('RGB',(1024,512))
        im.putdata([tuple(((v>>k)&31)*255//31 for k in (0,5,10)) for v in self.words])
        return im

def scaled_checkbox(parent, **kwargs):
    """Use DPI-sized indicator images with native checkbutton input semantics."""
    import tkinter.font as tkfont
    root=parent._root()
    scale=max(.25,float(parent.tk.call('tk','scaling'))*72/96)
    font=tkfont.nametofont('TkDefaultFont',root=root)
    size=max(12,round(16*scale),font.metrics('linespace')-2)
    cache=getattr(root,'_wcw_checkbox_images',None)
    if cache is None:
        cache={};root._wcw_checkbox_images=cache
    if size not in cache:
        from PIL import Image,ImageDraw,ImageTk
        images=[]
        for checked in (False,True):
            im=Image.new('RGBA',(size*3,size*3),(0,0,0,0))
            d=ImageDraw.Draw(im);n=size*3;w=max(3,round(n*.075))
            d.rounded_rectangle((w,w,n-w-1,n-w-1),radius=max(3,n//7),fill='#176bc0' if checked else '#ffffff',outline='#176bc0' if checked else '#737373',width=w)
            if checked:
                d.line([(round(n*.24),round(n*.51)),(round(n*.43),round(n*.70)),(round(n*.77),round(n*.31))],fill='white',width=max(3,n//9),joint='curve')
            images.append(ImageTk.PhotoImage(im.resize((size,size),Image.Resampling.LANCZOS),master=root))
        cache[size]=images
    off,on=cache[size]
    return tk.Checkbutton(parent,indicatoron=False,image=off,selectimage=on,
                          compound='left',relief='flat',offrelief='flat',
                          overrelief='flat',borderwidth=0,highlightthickness=max(1,round(scale)),
                          padx=max(3,round(5*scale)),pady=max(2,round(3*scale)),
                          anchor='w',**kwargs)

def fit_main_window(sw,sh,dpi_scale):
    # Preserve the reference layout aspect ratio; reserve desktop chrome.
    factor=min(dpi_scale,max(1,sw-32*dpi_scale)/1280,max(1,sh-96*dpi_scale)/720)
    return max(.25,factor)

def managed_window(parent, hide_root=False):
    """One foreground tool; preserve nested parent state and modal grabs."""
    parent=parent.winfo_toplevel()
    root=parent._root()
    previous=getattr(parent,'_wcw_active_child',None)
    if previous is not None and previous.winfo_exists():
        previous.destroy()
    win=tk.Toplevel(parent)
    parent._wcw_active_child=win
    old_grab=parent.grab_current()
    hidden=hide_root or parent is not root
    def hide_parent():
        if win.winfo_exists() and hidden and parent.winfo_exists():
            parent.withdraw()
    def restore(event):
        if event.widget is not win:return
        if not parent.winfo_exists():return
        if getattr(parent,'_wcw_active_child',None) is not win:return
        parent._wcw_active_child=None
        def resume():
            if not parent.winfo_exists() or getattr(parent,'_wcw_active_child',None) is not None:return
            if hidden:
                parent.deiconify();parent.lift()
            if old_grab is parent:
                try:parent.grab_set()
                except tk.TclError:pass
        parent.after_idle(resume)
    win.bind('<Destroy>',restore,add='+')
    win.after_idle(hide_parent)
    return win

def compact_dialog(parent):
    """Fit secondary dialogs to requested content instead of a 720p canvas."""
    win=managed_window(parent)
    win.resizable(False,False)
    def fit():
        if not win.winfo_exists():return
        win.update_idletasks()
        scale=max(.25,float(win.tk.call('tk','scaling'))*72/96)
        sw,sh=win.winfo_screenwidth(),win.winfo_screenheight()
        w=min(win.winfo_reqwidth(),max(1,sw-round(32*scale)))
        h=min(win.winfo_reqheight(),max(1,sh-round(96*scale)))
        win.geometry(f'{w}x{h}+{max(0,(sw-w)//2)}+{max(0,(sh-h-round(48*scale))//2)}')
    win.after_idle(fit)
    return win

def configure_editor_window(window):
    """Default to 720p client area, fitting smaller screens; allow larger displays."""
    scale=max(.5,float(window.tk.call('tk','scaling'))*72/96)
    sw,sh=window.winfo_screenwidth(),window.winfo_screenheight()
    available_w,available_h=max(1,sw-round(32*scale)),max(1,sh-round(96*scale))
    window.geometry(f'{min(round(1280*scale),available_w)}x{min(round(720*scale),available_h)}')
    window.minsize(min(round(480*scale),available_w),min(round(420*scale),available_h))
    window.resizable(False,False)

def install_window_modes(window,canvas):
    previous={'geometry':None,'state':'normal','layout':None}
    def set_mode(mode):
        if mode=='Fullscreen':
            if previous['layout'] is not None:return
            previous['geometry']=window.geometry()
            previous['state']=window.state()
            previous['layout']=[(widget,widget.pack_info()) for widget in window.pack_slaves()]
            for widget,options in previous['layout']:widget.pack_forget()
            canvas.pack(fill='both',expand=True)
            window.attributes('-fullscreen',True)
            canvas.focus_set()
        else:
            layout=previous['layout']
            if layout is not None:
                window.attributes('-fullscreen',False)
                window.state('normal')
                canvas.pack_forget()
                for widget,options in layout:widget.pack(**options)
                previous['layout']=None
                window.geometry(previous['geometry'])
            if mode=='Maximised':
                try:window.state('zoomed')
                except tk.TclError:window.attributes('-zoomed',True)
            else:window.state('normal')
    def toggle(event=None):
        if previous['layout'] is not None:
            set_mode('Windowed')
        else:set_mode('Fullscreen')
        return 'break'
    def escape(event=None):
        if previous['layout'] is not None:return toggle()
    window.bind('<F11>',toggle,add='+')
    canvas.bind('<Double-Button-1>',toggle,add='+')
    window.bind('<Escape>',escape,add='+')
    menu=tk.Menu(window,tearoff=False)
    for label,mode in [('Windowed','Windowed'),('Fullscreen renderer','Fullscreen')]:
        menu.add_command(label=label,command=lambda m=mode:set_mode(m))
    return menu

def responsive_actions(frame, actions):
    buttons=[tk.Button(frame,text=label,command=fn) for label,fn in actions]
    menu=tk.Menu(frame,tearoff=False)
    for label,fn in actions:menu.add_command(label=label,command=fn)
    compact=tk.Menubutton(frame,text='Editor actions  ▾',menu=menu,relief='raised')
    previous=[None]
    def layout(event=None):
        width=frame.winfo_width()
        cell=max(b.winfo_reqwidth() for b in buttons)+8
        cols=0 if width<850*float(frame.tk.call('tk','scaling'))*72/96 else max(1,min(len(buttons),width//cell))
        if cols==previous[0]:return
        old=previous[0];previous[0]=cols
        for widget in [compact,*buttons]:widget.grid_forget()
        for i in range(max(len(buttons),old or 0)+1):frame.grid_columnconfigure(i,weight=0)
        if not cols:
            frame.grid_columnconfigure(0,weight=1);compact.grid(row=0,column=0,sticky='ew',padx=3,pady=3)
        else:
            for i in range(cols):frame.grid_columnconfigure(i,weight=1)
            for i,b in enumerate(buttons):b.grid(row=i//cols,column=i%cols,sticky='ew',padx=2,pady=2)
    frame.bind('<Configure>',layout)
    frame.after_idle(layout)

def game_assets(parent):
    dlg=compact_dialog(parent);dlg.title('Original game assets')
    status=tk.StringVar(value='Select original BIN/CUE, extracted directory or BIG archive')
    scale=max(.25,float(dlg.tk.call('tk','scaling'))*72/96)
    tk.Label(dlg,textvariable=status,wraplength=round(650*scale)).pack(fill='x')
    browser=ttk.Frame(dlg);browser.pack(fill='both',expand=True)
    listing=tk.Listbox(browser,width=60,height=18,selectmode='extended')
    vertical=ttk.Scrollbar(browser,orient='vertical',command=listing.yview)
    horizontal=ttk.Scrollbar(browser,orient='horizontal',command=listing.xview)
    listing.configure(yscrollcommand=vertical.set,xscrollcommand=horizontal.set)
    browser.columnconfigure(0,weight=1);browser.rowconfigure(0,weight=1)
    listing.grid(row=0,column=0,sticky='nsew')
    vertical.grid(row=0,column=1,sticky='ns')
    horizontal.grid(row=1,column=0,sticky='ew')
    sources={};active_disc=[];history=[];mounted={}
    def show(items):
        sources.clear();sources.update(items);listing.delete(0,'end')
        for name in sources:listing.insert('end',name)
        status.set(f'{len(sources)} files or archive entries')
    def root_view():
        history.clear();show(dict(mounted))
    def mount(items):
        mounted.update(items);root_view()
    def open_disc():
        p=filedialog.askopenfilename(parent=dlg,filetypes=[('PS1 BIN/CUE/ISO','*.bin *.cue *.iso')])
        if not p:return
        try:
            disc=PSXDisc(p)
            active_disc[:]=[disc]
            mount({f'{Path(p).name}/{n}':(lambda n=n,d=disc:d.read(n)) for n in disc.entries })
            matches=sum(disc.entries.get(n,(-1,0))[0]==lba for n,lba in KNOWN_ASSET_LBAS.items())
            status.set(f'{len(sources)} filesystem entries; known LBA matches: {matches}/{len(KNOWN_ASSET_LBAS)}. XA exports preserve full raw sectors.')
            if matches!=len(KNOWN_ASSET_LBAS):
                messagebox.showwarning('Disc layout','Disc differs from reference LBA table. Using detected directory extents, not fixed offsets.',parent=dlg)

        except Exception as e:messagebox.showerror('Disc reader',str(e),parent=dlg)
    def reference_index():
        return DiscIndex(RESOURCE_DIR/'Filelist.txt')
    def verify_filelist():
        if not active_disc:
            messagebox.showinfo('Filelist verification','Open BIN/CUE first.',parent=dlg);return
        try:
            index=reference_index()
            count=sum(1 for _ in index.verified(active_disc[0],big_entries,include_records=True))
            messagebox.showinfo('Filelist verification',f'{count} verified root, member and bounded internal record entries. Internal records are slices, not standalone filesystem files.',parent=dlg)
        except Exception as e:messagebox.showwarning('Reference mismatch',str(e)+'\nUse ISO9660 and live archive browsing instead.',parent=dlg)
    def search_filelist():
        if not active_disc:return
        query=simpledialog.askstring('Disc search','Filename or path contains:',parent=dlg)
        if not query:return
        try:
            disc=active_disc[0];index=reference_index();matches={}
            for name,data in index.verified(disc,big_entries,include_records=True):
                if query.casefold() in name.casefold():matches[name]=lambda d=data:d
        except Exception as e:
            matches={}
            messagebox.showwarning('Reference search',str(e)+'\nUsing ISO9660 filenames instead.',parent=dlg)
        for name in disc.entries:
            if query.casefold() in name.casefold() and name not in matches:
                matches[name]=lambda n=name:disc.read(n)
        history.append((dict(sources),status.get()));show(matches)
        status.set(f'{len(matches)} search matches')
    def extract_game():
        if not active_disc:
            messagebox.showinfo('Extract game structure','Open BIN/CUE or ISO first.',parent=dlg);return
        folder=filedialog.askdirectory(parent=dlg,title='Choose parent folder for extracted game')
        if not folder:return
        root=Path(folder)/'WCW Backstage Assault'
        if root.exists():
            messagebox.showerror('Extract game structure','Choose a location without an existing WCW Backstage Assault folder.',parent=dlg);return
        def decode_container(data):
            if data[:2] in (b'\x10\xfb',b'\x11\xfb'):
                return decode_refpack(data)[0]
            return None
        try:
            status.set('Extracting original game structure…');dlg.update_idletasks()
            counts,errors=export_game_structure(active_disc[0],root,resource_children,decode_container)
            status.set(f'Extracted {counts["roots"]} disc files; {len(errors)} errors')
            messagebox.showinfo('Extract game structure',f'{counts["roots"]} disc files; {counts["containers"]} containers expanded; {counts["files"]} leaf files; {len(errors)} errors.\n{root}',parent=dlg)
        except Exception as e:messagebox.showerror('Extract game structure',str(e),parent=dlg)
    def raw_batch(all_mounted=False,recursive=False):
        items=list(mounted.items()) if all_mounted else [(listing.get(i),sources[listing.get(i)]) for i in listing.curselection()]
        if not items:return
        folder=filedialog.askdirectory(parent=dlg)
        if not folder:return
        import tempfile
        root=Path(tempfile.mkdtemp(prefix='WCW-raw-',dir=folder));count=0;errors=[]
        for i,(name,reader) in enumerate(items):
            try:
                parts=[safe_component(part) for part in name.replace('\\','/').split('/') if part]
                target=root.joinpath(*parts[:-1],f'{i:06d}_{parts[-1]}')
                target.parent.mkdir(parents=True,exist_ok=True)
                count+=export_raw(reader(),target,resource_children,recursive)
            except Exception as e:errors.append(f'{name}: {e}')
        if errors:(root/'errors.txt').write_text('\n'.join(errors),encoding='utf-8')
        messagebox.showinfo('Raw extraction',f'{count} files written; {len(errors)} errors.\n{root}',parent=dlg)
    def open_dir():
        p=filedialog.askdirectory(parent=dlg)
        if p:mount({str(f.resolve()):f.read_bytes for f in Path(p).rglob('*') if f.is_file()})
    def open_big():
        paths=filedialog.askopenfilenames(parent=dlg,filetypes=[('Game archives and textures','*.big *.pup *.psh'),('Game archives','*.big'),('PUP textures','*.pup'),('PSH textures','*.psh')])
        if paths:mount({str(Path(p).resolve()):Path(p).read_bytes for p in paths})
    def remove_mount():
        if history:
            messagebox.showinfo('Mounted archives','Return to mounted archives first.',parent=dlg);return
        for i in listing.curselection():mounted.pop(listing.get(i),None)
        root_view()
    def window_inspector():
        ids=listing.curselection()
        if not ids:return
        name=listing.get(ids[0])
        try:im,meta=decode_asset_image(sources[name]())
        except Exception as e:messagebox.showerror('Texture window',str(e),parent=dlg);return
        win=compact_dialog(dlg);win.title('PS1 texture window: '+name)
        tk.Label(win,text='Source image treated as page origin (0,0); missing texels remain transparent.').pack()
        fields=tk.Frame(win);fields.pack()
        values=[]
        for i,label in enumerate(('Mask X','Mask Y','Offset X','Offset Y','Page crop X','Page crop Y')):
            tk.Label(fields,text=label).grid(row=i,column=0)
            v=tk.StringVar(value='0');values.append(v)
            tk.Entry(fields,textvariable=v,width=10).grid(row=i,column=1)
        label=tk.Label(win);label.pack()
        info=tk.StringVar();tk.Label(win,textvariable=info).pack()
        def render():
            try:
                mx,my,ox,oy,x,y=(int(v.get(),0) for v in values)
                if not 0<=x<im.width or not 0<=y<im.height:raise ValueError('Crop origin outside image')
                page=im.crop((x,y,min(x+256,im.width),min(y+256,im.height)))
                result=psx_window_preview(page,mx,my,ox,oy)
                photo=ImageTk.PhotoImage(result.resize((512,512),Image.Resampling.NEAREST))
                label.configure(image=photo);label.image=photo
                info.set(f'GP0 E2: {0xe2000000|mx|(my<<5)|(ox<<10)|(oy<<15):08X}')
            except Exception as e:info.set(str(e))
        tk.Button(win,text='Apply texture window',command=render).pack()
        render()
    def vram_inspector():
        vram=PSXTextureVRAM()
        win=compact_dialog(dlg);win.title('Native PS1 texture VRAM')
        status=tk.StringVar(value='Select TIM assets in Game Assets and upload in order.')
        tk.Label(win,textvariable=status,wraplength=800).pack()
        image=tk.Label(win);image.pack()
        fields=tk.Frame(win);fields.pack()
        values=[]
        for i,n in enumerate(('TPAGE','CLUT','Mask X','Mask Y','Offset X','Offset Y')):
            tk.Label(fields,text=n).grid(row=i//3*2,column=i%3)
            v=tk.StringVar(value='0');values.append(v)
            tk.Entry(fields,textvariable=v,width=12).grid(row=i//3*2+1,column=i%3)
        def show(im):
            im.thumbnail((800,512),Image.Resampling.NEAREST)
            photo=ImageTk.PhotoImage(im);image.configure(image=photo);image.image=photo
        def upload():
            ids=listing.curselection()
            if not ids:return
            try:
                for i in ids:vram.load_tim(sources[listing.get(i)]())
                show(vram.overview());status.set(f'{len(vram.uploads)} uploaded rectangles; later uploads overwrite earlier words')
            except Exception as e:status.set(str(e))
        def page():
            try:
                t,c,*w=[int(v.get(),0) for v in values]
                if not 0<=t<=65535 or not 0<=c<=32767:raise ValueError('Invalid TPAGE or CLUT')
                show(vram.page(t,c,tuple(w)).resize((512,512),Image.Resampling.NEAREST))
                status.set(f'TPAGE {t:#06x}, CLUT {c:#06x}')
            except Exception as e:status.set(str(e))
        def clear():
            vram.__init__();show(vram.overview());status.set('VRAM cleared')
        bar=tk.Frame(win);bar.pack()
        for n,fn in [('Upload selected TIM',upload),('VRAM overview',lambda:show(vram.overview())),('Sample page',page),('Clear',clear)]:
            tk.Button(bar,text=n,command=fn).pack(side='left')
        show(vram.overview())
    def layer_compositor():
        win=compact_dialog(dlg);win.title('Texture layer compositor')
        layers=[];current=[None]
        lb=tk.Listbox(win,width=75,height=8);lb.pack(fill='x')
        preview=tk.Label(win);preview.pack()
        status2=tk.StringVar();tk.Label(win,textvariable=status2).pack()
        fields=tk.Frame(win);fields.pack()
        vals=[tk.StringVar(value=v) for v in ('0','0','0','0','100','alpha')]
        for i,(name,var) in enumerate(zip(('X','Y','Palette','Rotation','Opacity %','Blend'),vals)):
            tk.Label(fields,text=name).grid(row=i,column=0)
            if i==5:tk.OptionMenu(fields,var,'alpha','half','add','subtract','quarter').grid(row=i,column=1)
            else:tk.Entry(fields,textvariable=var,width=12).grid(row=i,column=1)
        def render():
            from PIL import ImageChops
            canvas=Image.new('RGBA',(512,512))
            for l in layers:
                if not l['visible']:continue
                im,_=decode_asset_image(l['data'],l['palette'])
                im=im.rotate(-l['rotation'],expand=True)
                im.putalpha(im.getchannel('A').point(lambda v:v*l['opacity']//100))
                tile=Image.new('RGBA',canvas.size);tile.paste(im,(l['x'],l['y']))
                mode=l['blend']
                if mode=='alpha':canvas=Image.alpha_composite(canvas,tile)
                else:
                    b=canvas.convert('RGB');f=tile.convert('RGB')
                    if mode=='half':mixed=Image.blend(b,f,.5)
                    elif mode=='add':mixed=ImageChops.add(b,f)
                    elif mode=='subtract':mixed=ImageChops.subtract(b,f)
                    else:mixed=ImageChops.add(b,f.point(lambda v:v//4))
                    mixed.putalpha(tile.getchannel('A'));canvas=Image.alpha_composite(canvas,mixed)
            current[0]=canvas;photo=ImageTk.PhotoImage(canvas);preview.configure(image=photo);preview.image=photo
        def redraw(index=None):
            lb.delete(0,'end')
            for l in layers:lb.insert('end',('Visible | ' if l['visible'] else 'Hidden | ')+l['name'])
            if index is not None and 0<=index<len(layers):lb.selection_set(index)
            try:render();status2.set('512 x 512 diagnostic canvas')
            except Exception as e:current[0]=None;status2.set(str(e))
        def add():
            ids=listing.curselection()
            if not ids:return
            try:
                name=listing.get(ids[0]);data=sources[name]();decode_asset_image(data)
                layers.append(dict(name=name,data=data,x=0,y=0,palette=0,rotation=0,opacity=100,blend='alpha',visible=True));redraw(len(layers)-1)
            except Exception as e:status2.set(str(e))
        def selected():
            ids=lb.curselection();return ids[0] if ids else None
        def select(event=None):
            i=selected()
            if i is not None:
                for v,k in zip(vals,('x','y','palette','rotation','opacity','blend')):v.set(str(layers[i][k]))
        def apply():
            i=selected()
            if i is None:return
            try:
                x,y,p,r,o=(int(v.get(),0) for v in vals[:5])
                if not 0<=o<=100 or not 0<=r<=360 or abs(x)>8192 or abs(y)>8192:raise ValueError('Invalid layer parameters')
                decode_asset_image(layers[i]['data'],p)
                layers[i].update(x=x,y=y,palette=p,rotation=r,opacity=o,blend=vals[5].get());redraw(i)
            except Exception as e:status2.set(str(e))
        def move(delta):
            i=selected()
            if i is not None and 0<=i+delta<len(layers):
                layers[i],layers[i+delta]=layers[i+delta],layers[i];redraw(i+delta);select()
        def toggle():
            i=selected()
            if i is not None:layers[i]['visible']=not layers[i]['visible'];redraw(i)
        def remove():
            i=selected()
            if i is not None:layers.pop(i);redraw()
        def export():
            if current[0] is None:return
            p=filedialog.asksaveasfilename(parent=win,defaultextension='.png')
            if p:
                try:
                    with Path(p).open('xb') as f:current[0].save(f,format='PNG')
                except Exception as e:status2.set(str(e))
        lb.bind('<<ListboxSelect>>',select)
        bar=tk.Frame(win);bar.pack()
        for t,fn in [('Add selected asset',add),('Apply',apply),('Earlier',lambda:move(-1)),('Later',lambda:move(1)),('Hide/show',toggle),('Remove',remove),('Export PNG',export)]:
            tk.Button(bar,text=t,command=fn).pack(side='left')
        redraw()
    def blend_inspector():
        ids=listing.curselection()
        if not ids:return
        try:
            data=sources[listing.get(ids[0])]()
            if data.startswith(bytes.fromhex('10fb')):data,_=decode_refpack(data)
            original,meta=decode_psx_tim(data)
            win=compact_dialog(dlg);win.title('PS1 STP and blending preview')
            palette=tk.IntVar(value=0);mode=tk.IntVar(value=0);overlay=tk.BooleanVar(value=True)
            bg=tk.StringVar(value='128,128,128')
            label=tk.Label(win);label.pack()
            info=tk.StringVar();tk.Label(win,textvariable=info).pack()
            def render(*args):
                try:
                    rgb=tuple(int(v) for v in bg.get().split(','))
                    if len(rgb)!=3 or any(not 0<=v<=255 for v in rgb):raise ValueError('Background requires three RGB bytes')
                    size,words=psx_stp_words(data,palette.get())
                    im=psx_blend_preview(size,words,rgb,mode.get(),overlay.get())
                    im.thumbnail((512,512),Image.Resampling.NEAREST)
                    photo=ImageTk.PhotoImage(im);label.configure(image=photo);label.image=photo
                    info.set(f'STP texels: {sum(bool(v&32768) for v in words)} / {len(words)}')
                except Exception as e:info.set(str(e))
            tk.Label(win,text='CLUT palette').pack()
            tk.Spinbox(win,from_=0,to=max(0,meta.get('palettes',0)-1),textvariable=palette,state='readonly',command=render).pack()
            for i,t in enumerate(('Half background + half foreground','Add','Subtract','Add quarter foreground')):
                tk.Radiobutton(win,text=t,variable=mode,value=i,command=render).pack(anchor='w')
            scaled_checkbox(win,text='STP overlay (magenta)',variable=overlay,command=render).pack()
            tk.Label(win,text='Background RGB').pack();tk.Entry(win,textvariable=bg).pack()
            tk.Button(win,text='Refresh',command=render).pack();render()
        except Exception as e:messagebox.showerror('Blend preview',str(e),parent=dlg)
    def stp_inspector():
        ids=listing.curselection()
        if not ids:return
        try:
            import struct
            data=sources[listing.get(ids[0])]()
            if data.startswith(bytes.fromhex('10fb')):data,_=decode_refpack(data)
            im,meta=decode_psx_tim(data)
            mode=meta['mode']
            if mode not in (0,1,2):raise ValueError('STP applies to RGB555 words, not 24-bit pixels')
            p=8
            if meta['clut']:
                size=struct.unpack_from('<I',data,p)[0]
                words=data[p+12:p+size];p+=size
                kind='CLUT words'
            else:
                size=struct.unpack_from('<I',data,p)[0];words=data[p+12:p+size];kind='pixel words'
            vals=[v[0] for v in struct.iter_unpack('<H',words)]
            messagebox.showinfo('STP inspection',f'{kind}: {len(vals)}\\nSTP set: {sum(bool(v&0x8000) for v in vals)}\\nZero words: {vals.count(0)}\\nSTP is not an ordinary alpha channel.',parent=dlg)
        except Exception as e:messagebox.showerror('STP inspection',str(e),parent=dlg)
    def raw_layout():
        ids=listing.curselection()
        if not ids:return
        name=listing.get(ids[0])
        try:
            data=sources[name]()
            if data.startswith(bytes.fromhex('10fb')):data,_=decode_refpack(data)
        except Exception as e:messagebox.showerror('Raw texture',str(e),parent=dlg);return
        win=compact_dialog(dlg);win.title('Raw texture layout: '+name)
        tk.Label(win,text=f'{len(data):,} source bytes; offsets and stride are in bytes').pack()
        fields=tk.Frame(win);fields.pack()
        defaults=[('Width',64),('Height',64),('Row stride',128),('Pixel offset',0),('Bits per pixel',16),('Palette offset',0)]
        values=[]
        for i,(label,value) in enumerate(defaults):
            tk.Label(fields,text=label).grid(row=i,column=0,sticky='w')
            v=tk.StringVar(value=str(value));values.append(v)
            tk.Entry(fields,textvariable=v,width=15).grid(row=i,column=1)
        preview=tk.Label(win);preview.pack()
        info=tk.StringVar();tk.Label(win,textvariable=info,wraplength=600).pack()
        current=[None]
        def render():
            try:
                im=decode_raw_texture(data,*(int(v.get(),0) for v in values))
                current[0]=im;view=im.copy();view.thumbnail((512,512))
                photo=ImageTk.PhotoImage(view);preview.configure(image=photo);preview.image=photo
                info.set(f'{im.width} x {im.height} decoded; preview only')
            except Exception as e:
                current[0]=None;preview.configure(image='');preview.image=None;info.set(str(e))
        def export():
            if current[0] is None:return
            p=filedialog.asksaveasfilename(parent=win,defaultextension='.png',filetypes=[('PNG','*.png')])
            if p:
                try:
                    with Path(p).open('xb') as f:current[0].save(f,format='PNG')
                except Exception as e:info.set(str(e))
        tk.Button(win,text='Decode layout',command=render).pack()
        tk.Button(win,text='Export PNG',command=export).pack()
        render()
    def preview_image():
        selected=listing.curselection()
        if not selected:return
        name=listing.get(selected[0])
        try:
            data=sources[name]()
            if data.startswith(bytes.fromhex('10fb')):data,_=decode_refpack(data)
            original,meta=decode_asset_image(data)
            win=managed_window(dlg);win.title('Image preview: '+name)
            configure_preview_window(win)
            info=tk.StringVar()
            metadata=tk.Label(win,textvariable=info,justify='left',anchor='w')
            metadata.pack(fill='x',padx=6,pady=3)
            metadata.bind('<Configure>',lambda event:metadata.configure(wraplength=max(1,event.width-12)))
            body=tk.Frame(win);body.pack(fill='both',expand=True)
            controls=tk.LabelFrame(body,text='Image adjustments',padx=5,pady=4)
            controls.pack(side='right',fill='y',padx=(3,6),pady=3)
            viewer=ImagePreview(body,('Original','Adjusted'))
            viewer.pack(side='left',fill='both',expand=True)
            viewer.mode.set('Adjusted');viewer.layout()
            left,right=viewer.panes
            left.set_image(original)
            palette=tk.IntVar(value=0);image_index=tk.IntVar(value=0);rotation=tk.IntVar(value=0)
            mirror_u=tk.BooleanVar();mirror_v=tk.BooleanVar()
            rgba=[tk.IntVar(value=100) for _ in range(4)]
            current=[original]
            def refresh(*args):
                try:
                    im,details=decode_asset_image(data,palette.get(),image_index.get())
                    if meta.get('images',1)>1:left.set_image(im)
                    if mirror_u.get():im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                    if mirror_v.get():im=im.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
                    im=im.rotate(-rotation.get(),expand=True)
                    im=Image.merge('RGBA',tuple(ch.point([min(255,i*v.get()//100) for i in range(256)]) for ch,v in zip(im.split(),rgba)))
                    current[0]=im;right.set_image(im)
                    details=dict(details)
                    details.setdefault('format','TIM' if data.startswith(b'\x10\0\0\0') else 'Standard image')
                    fields=' | '.join(f'{k}: {v}' for k,v in details.items())
                    info.set(f'{len(data):,} decoded source bytes | RGBA preview'+(' | '+fields if fields else ''))
                except (ValueError,tk.TclError):return
            def reset():
                palette.set(0);image_index.set(0);rotation.set(0);mirror_u.set(False);mirror_v.set(False)
                for v in rgba:v.set(100)
                refresh()
            def export_png():
                p=filedialog.asksaveasfilename(parent=win,defaultextension='.png',filetypes=[('PNG','*.png')])
                if p:
                    try:
                        with Path(p).open('xb') as f:current[0].save(f,format='PNG')
                    except Exception as e:messagebox.showerror('PNG export',str(e),parent=win)
            if meta.get('images',1)>1:
                tk.Label(controls,text='Image / glyph / mask index').pack(anchor='w')
                tk.Spinbox(controls,from_=0,to=meta['images']-1,textvariable=image_index,command=refresh,state='readonly',width=10).pack(anchor='w')
            tk.Label(controls,text='CLUT palette').pack(anchor='w')
            tk.Spinbox(controls,from_=0,to=max(0,meta.get('palettes',0)-1),textvariable=palette,command=refresh,state='readonly',width=10).pack(anchor='w')
            for label,v,maximum,step in [('Rotation',rotation,360,90), *[(label+' %',v,200,1) for label,v in zip(('Red','Green','Blue','Alpha'),rgba)]]:
                row=tk.Frame(controls);row.pack(fill='x')
                tk.Label(row,text=label,width=8,anchor='w').pack(side='left')
                tk.Scale(row,from_=0,to=maximum,resolution=step,orient='horizontal',variable=v,command=refresh,length=100).pack(side='left',fill='x',expand=True)
            scaled_checkbox(controls,text='Mirror horizontal',variable=mirror_u,command=refresh).pack(anchor='w')
            scaled_checkbox(controls,text='Mirror vertical',variable=mirror_v,command=refresh).pack(anchor='w')
            tk.Button(controls,text='Reset original',command=reset).pack(fill='x')
            tk.Button(controls,text='Export adjusted PNG',command=export_png).pack(fill='x')
            refresh()
        except Exception as e:messagebox.showerror('Image preview',str(e),parent=dlg)
    def model_inventory():
        import hashlib,csv
        rows=[]
        def scan(root,chain,data,depth):
            if depth>8 or len(rows)>=50000:return
            stored=data
            kind='Unknown';error=''
            try:
                if data.startswith(b'\x10\xfb'):data,_=decode_refpack(data)
                if data[:4] in (b'BIGF',b'BIG4'):kind='BIG'
                elif data[:4]==b'\x10\0\0\0':
                    decode_psx_tim(data);kind='TIM'
                elif data[:4]==b'A\0\0\0':kind='TMD candidate'
                elif any(x in chain.lower() for x in ('costu','caw','model','mesh')):kind='Model/appearance candidate'
            except Exception as e:error=str(e)
            rows.append((root,chain,kind,len(stored),len(data),hashlib.sha256(stored).hexdigest(),hashlib.sha256(data).hexdigest(),data[:32].hex(),error))
            if kind=='BIG':
                try:
                    occurrences={}
                    for name,offset,size in big_entries(data,occurrences=True):
                        occurrence=occurrences.get(name,0)+1
                        occurrences[name]=occurrence
                        label=name if occurrence==1 else f'{name}#{occurrence}'
                        scan(root,chain+'/'+label,data[offset:offset+size],depth+1)
                except Exception as e:rows.append((root,chain,'Archive error',0,0,'','','',str(e)))
        targets={'CAW_DATA.BIG','CAW_PSX.BIG','COSTUMES.BIG','MOD3D.BIG','FE_PINUP.BIG'}
        for name,reader in mounted.items():
            if Path(name).name.upper() not in targets:continue
            try:scan(name,Path(name).name,reader(),0)
            except Exception as e:rows.append((name,name,'Read error',0,0,'','','',str(e)))
        if not rows:
            messagebox.showinfo('Model inventory','Mount original model archives first.',parent=dlg);return
        target=filedialog.asksaveasfilename(parent=dlg,defaultextension='.csv',initialfile='wcw_model_inventory.csv')
        if not target:return
        try:
            with open(target,'x',newline='',encoding='utf-8') as f:
                writer=csv.writer(f);writer.writerow(('source','entry_path','classification','stored_size','decoded_size','stored_sha256','decoded_sha256','decoded_header','error'));writer.writerows(rows)
            status.set(f'Exported {len(rows)} inventory rows; candidate classifications are not verified model formats.')
        except Exception as e:messagebox.showerror('Model inventory',str(e),parent=dlg)
    def psh_texture_finder():
        win=managed_window(dlg);win.title('.psh texture finder / viewer')
        configure_preview_window(win)
        summary=tk.StringVar(value='Finding .psh textures in mounted assets…')
        tk.Label(win,textvariable=summary,anchor='w').pack(fill='x',padx=6)
        def progress(i,total,path):
            summary.set(f'Scanning source {i}/{total}: {path}')
            win.update_idletasks()
        records,errors=find_psh(mounted or sources,
            lambda data:big_entries(data,occurrences=True),
            lambda data:decode_refpack(data)[0],progress)
        mapping=load_arena_map(RESOURCE_DIR/'arena_texture_map.csv')
        groups=catalogue_groups(records,mapping)
        summary.set(f'{len(records)} PSH textures (including embedded PUP) in {len(groups)} groups | {len(errors)} scan errors | arena names only where mapped')
        split=ttk.Panedwindow(win,orient='horizontal');split.pack(fill='both',expand=True)
        names=ttk.Frame(split);split.add(names,weight=1)
        actions=ttk.Frame(names);actions.pack(fill='x')
        tree_area=ttk.Frame(names);tree_area.pack(fill='both',expand=True)
        tree=ttk.Treeview(tree_area,show='tree',selectmode='browse')
        tree.column('#0',width=300,minwidth=160,stretch=True)
        scroll=ttk.Scrollbar(tree_area,orient='vertical',command=tree.yview)
        hscroll=ttk.Scrollbar(tree_area,orient='horizontal',command=tree.xview)
        tree.configure(yscrollcommand=scroll.set,xscrollcommand=hscroll.set)
        tree_area.columnconfigure(0,weight=1);tree_area.rowconfigure(0,weight=1)
        tree.grid(row=0,column=0,sticky='nsew');scroll.grid(row=0,column=1,sticky='ns')
        hscroll.grid(row=1,column=0,sticky='ew')
        items={}
        from collections import Counter
        counts=Counter()
        for group,entries in groups.items():
            for depth in range(1,len(group)+1):counts[group[:depth]]+=len(entries)
        nodes={():''}
        for group,entries in groups.items():
            for depth in range(1,len(group)+1):
                prefix=group[:depth]
                if prefix not in nodes:
                    nodes[prefix]=tree.insert(nodes[prefix[:-1]],'end',text=f'{prefix[-1]} ({counts[prefix]})',open=False)
            parent_id=nodes[group]
            duplicates=Counter(record.filename.casefold() for record in entries)
            for record in entries:
                label_text=record.filename
                if record.filename.casefold().endswith('.pup'):label_text+=' / embedded.psh'
                if duplicates[record.filename.casefold()]>1:
                    label_text+=' — '+record.path
                try:
                    image_names=psh_image_names(unwrap_psh(record.stored,lambda d:decode_refpack(d)[0]))
                except Exception:
                    image_names=()
                if len(image_names)>1:label_text+=f' ({len(image_names)} textures)'
                node=tree.insert(parent_id,'end',text=label_text,open=False)
                items[node]=(record,0)
                if len(image_names)>1:
                    for index,name in enumerate(image_names):
                        frame=f' — Frame {index+1}' if record.filename.casefold()=='wcwicons.psh' and len(image_names)==3 else ''
                        child=tree.insert(node,'end',text=f'{index:04d} | {name}{frame}')
                        items[child]=(record,index)
        from tkinter import font as tkfont
        font=tkfont.nametofont('TkDefaultFont')
        tree.column('#0',width=max(300,min(650,max((font.measure(tree.item(node,'text'))+45 for node in items),default=300))))
        def expand_all(opened):
            pending=list(tree.get_children())
            while pending:
                node=pending.pop();children=tree.get_children(node)
                if children:tree.item(node,open=opened);pending.extend(children)
        ttk.Button(actions,text='Expand all',command=lambda:expand_all(True)).pack(side='left')
        ttk.Button(actions,text='Collapse all',command=lambda:expand_all(False)).pack(side='left')
        if errors:
            def show_errors():
                messagebox.showwarning('Texture finder scan errors','\n'.join(f'{path}: {error}' for path,error in errors[:20])+('\n…' if len(errors)>20 else ''),parent=win)
            ttk.Button(actions,text='Scan errors',command=show_errors).pack(side='left')
        panel=ttk.Frame(split);split.add(panel,weight=3)
        info=tk.StringVar(value='Expand a category and select a texture.')
        label=tk.Label(panel,textvariable=info,justify='left',anchor='w')
        label.pack(fill='x',padx=4)
        label.bind('<Configure>',lambda event:label.configure(wraplength=max(1,event.width-8)))
        row=ttk.Frame(panel);row.pack(fill='x')
        idx=tk.IntVar(value=0)
        ttk.Label(row,text='Image index:').pack(side='left')
        picker=ttk.Spinbox(row,from_=0,to=0,textvariable=idx,width=6,state='disabled')
        picker.pack(side='left')
        play=ttk.Button(row,text='Play animation',state='disabled');play.pack(side='left')
        export_all=ttk.Button(row,text='Export all textures as PNG',state='disabled');export_all.pack(side='left')
        thumb_frame=ttk.Frame(panel)
        thumb_nav=ttk.Frame(thumb_frame);thumb_nav.pack(fill='x')
        thumb_row=ttk.Frame(thumb_frame);thumb_row.pack(fill='x')
        page_label=tk.StringVar()
        ttk.Label(thumb_nav,textvariable=page_label).pack(side='left')
        viewer=ImagePreview(panel);viewer.pack(fill='both',expand=True)
        pane=viewer.panes[0]
        selected=[None,None,()]
        preview_cache={}
        thumb_page=[0]
        animation=[None]
        page_size=4
        def stop():
            if animation[0] is not None:
                win.after_cancel(animation[0]);animation[0]=None
            play.configure(text='Play animation')
        def decode(index):
            if index in preview_cache:return preview_cache[index]
            image,meta=decode_asset_image(selected[1],image_index=index)
            # Cache only the small confirmed save-icon animation, not arbitrary textures.
            if selected[0].filename.casefold()=='wcwicons.psh' and len(selected[2])==3 and image.width*image.height<=4096:
                preview_cache[index]=(image,meta)
            return image,meta
        def render():
            record,data,names=selected
            if record is None:return
            try:
                image,meta=decode(idx.get())
                pane.set_image(image)
                info.set(arena_description(record,mapping)+f'{record.path} | {image.width} × {image.height} px | '+ ' | '.join(f'{k}: {v}' for k,v in meta.items()))
            except Exception as exc:
                pane.clear_image()
                info.set(f'{record.path} | Preview unavailable: {exc}')
        def manual(index=None):
            stop()
            if index is not None:idx.set(index)
            render()
            if idx.get()//page_size!=thumb_page[0]:show_thumbnails(idx.get()//page_size)
        picker.configure(command=manual)
        def show_thumbnails(page=0):
            for widget in thumb_row.winfo_children():widget.destroy()
            count=len(selected[2])
            if count<=1:
                thumb_frame.pack_forget();return
            thumb_frame.pack(fill='x',before=viewer)
            page=max(0,min(page,(count-1)//page_size));thumb_page[0]=page
            first=page*page_size;end=min(first+page_size,count)
            page_label.set(f'Textures {first+1}–{end} of {count}')
            prev.configure(state='normal' if page else 'disabled')
            nxt.configure(state='normal' if end<count else 'disabled')
            for index in range(first,end):
                name=selected[2][index]
                try:
                    image,_=decode(index)
                    thumb=image.copy()
                    thumb.thumbnail((64,64),Image.Resampling.NEAREST)
                    if max(thumb.size)<64:
                        factor=64/max(thumb.size)
                        thumb=thumb.resize(tuple(max(1,round(n*factor)) for n in thumb.size),Image.Resampling.NEAREST)
                    photo=ImageTk.PhotoImage(thumb,master=win)
                    button=ttk.Button(thumb_row,text=f'{index}: {name}',image=photo,compound='top',command=lambda i=index:manual(i))
                    button.image=photo
                except Exception:
                    button=ttk.Button(thumb_row,text=f'{index}: {name} (unavailable)',command=lambda i=index:manual(i))
                button.pack(side='left',padx=2)
        prev=ttk.Button(thumb_nav,text='Previous',command=lambda:show_thumbnails(thumb_page[0]-1));prev.pack(side='right')
        nxt=ttk.Button(thumb_nav,text='Next',command=lambda:show_thumbnails(thumb_page[0]+1));nxt.pack(side='right')
        def tick():
            idx.set((idx.get()+1)%len(selected[2]));render()
            animation[0]=win.after(250,tick)
        def toggle():
            if animation[0] is not None:stop();return
            play.configure(text='Stop animation')
            animation[0]=win.after(250,tick)
        play.configure(command=toggle)
        def export_images():
            stop()
            record,data,names=selected
            if record is None:return
            folder=filedialog.askdirectory(parent=win,title='Choose parent folder for exported textures')
            if not folder:return
            try:
                root,written,failures=export_psh_pngs(data,record.filename,folder,decode_asset_image)
                message=f'Exported {len(written)} of {len(names)} textures to:\n{root}'
                if failures:messagebox.showwarning('PNG export',message+'\n'+ '\n'.join(f'Image {i}: {error}' for i,error in failures[:10]),parent=win)
                else:messagebox.showinfo('PNG export',message,parent=win)
            except Exception as exc:messagebox.showerror('PNG export',str(exc),parent=win)
        export_all.configure(command=export_images)
        def select(event=None):
            ids=tree.selection()
            if not ids or ids[0] not in items:return
            record,index=items[ids[0]]
            stop()
            if selected[0] is record:
                manual(index);return
            selected[:]=[None,None,()];preview_cache.clear();pane.clear_image();idx.set(index)
            show_thumbnails()
            picker.configure(to=0,state='disabled');play.configure(state='disabled');export_all.configure(state='disabled')
            win.title('.psh texture finder / viewer: '+record.filename)
            try:
                data=unwrap_psh(record.stored,lambda d:decode_refpack(d)[0])
                names=psh_image_names(data);count=len(names)
                selected[:]=[record,data,names]
                picker.configure(to=count-1,state='readonly' if count>1 else 'disabled')
                if record.filename.casefold()=='wcwicons.psh' and count==3:play.configure(state='normal')
                export_all.configure(state='normal')
                viewer.fit_window();render();show_thumbnails(index//page_size)
            except Exception as exc:
                info.set(f'{record.path} | Preview unavailable: {exc}')
        tree.bind('<<TreeviewSelect>>',select)
        def cleanup(event):
            if event.widget is win and animation[0] is not None:
                win.after_cancel(animation[0]);animation[0]=None
        win.bind('<Destroy>',cleanup,add='+')
        if not records:info.set('No PSH textures found. Mount a disc, BIG archive, PUP file or extracted directory first.')
    def add_images():
        paths=filedialog.askopenfilenames(parent=dlg,filetypes=[('Exported images','*.png *.bmp *.jpg *.jpeg')])
        if paths:mount({str(Path(p).resolve()):Path(p).read_bytes for p in paths})
    def browse_selected():
        selected=listing.curselection()
        if not selected:return
        name=listing.get(selected[0])
        try:
            data=sources[name]()
            for layer in range(128):
                result=candidate_decode(data)
                if result is None:break
                data,_=result
            else:raise ValueError('Compression safety limit reached')
            entries=resource_children(data)
            if entries is None:raise ValueError('No supported internal directory; use Inspect entry or Export stored entry')
            history.append((dict(sources),status.get()))
            show({f'{i:06d} | {n or "(unnamed)"}':(lambda o=o,z=z,d=data:d[o:o+z]) for i,(n,o,z) in enumerate(entries)})
            status.set(f'{name}: {len(entries)} entries; stored bytes preserved')
        except Exception as e:messagebox.showerror('BIG browser',str(e),parent=dlg)
    def extract_all():
        import json, hashlib, tempfile, re
        if not mounted:return
        folder=filedialog.askdirectory(parent=dlg)
        if not folder:return
        root=Path(tempfile.mkdtemp(prefix='WCW-extracted-',dir=folder))
        counts={'files':0,'archives':0,'decoded':0,'provisional':0,'unresolved':0,'errors':0}
        def safe(name):
            return re.sub(r'[^A-Za-z0-9_.-]', '_', name).strip('.')[:100] or 'unnamed'
        with (root/'manifest.jsonl').open('x',encoding='utf-8') as manifest:
            def record(**row):
                manifest.write(json.dumps(row,ensure_ascii=True)+'\n');manifest.flush()
            def walk(data,target,chain,depth=0):
                original=data
                layers=[]
                try:
                    if depth>128:raise ValueError('Nesting safety limit reached')
                    previous=data
                    while True:
                        result=candidate_decode(data)
                        if result is None:break
                        if len(layers)>=128:raise ValueError('Compression safety limit reached')
                        data,layer=result
                        if layer.get('routing')=='provisional':
                            counts['provisional']+=1
                            stored=target.with_name(target.name+f'.layer{len(layers)}.stored')
                            with stored.open('xb') as f:f.write(previous)
                            layer.update(stored_path=str(stored.relative_to(root)),stored_sha256=hashlib.sha256(previous).hexdigest(),decoded_sha256=hashlib.sha256(data).hexdigest())
                        layers.append(layer);counts['decoded']+=1
                        previous=data
                    children=resource_children(data)
                    if children is not None:
                        if data[:4] not in (b'BIGF',b'BIG4') and data[:2]!=bytes.fromhex('c0fb'):
                            with target.with_name(target.name+'.container').open('xb') as f:f.write(data)
                        target.mkdir();counts['archives']+=1
                        record(chain=chain,kind='archive',layers=layers,entries=len(children))
                        for i,(name,offset,size) in enumerate(children):
                            walk(data[offset:offset+size],target/(f'{i:06d}_'+safe(name)),chain+[{'name':name,'index':i,'offset':offset,'size':size}],depth+1)
                        return
                    unresolved=data[:2] in (bytes.fromhex('19fb'),bytes.fromhex('4bfb'),bytes.fromhex('c0fb'),bytes.fromhex('11fb'),bytes.fromhex('30fb'),bytes.fromhex('31fb'),bytes.fromhex('32fb'),bytes.fromhex('33fb'),bytes.fromhex('34fb'),bytes.fromhex('35fb'),bytes.fromhex('46fb'),bytes.fromhex('47fb'),bytes.fromhex('4afb'),bytes.fromhex('4a31')) or data[:4] in (b'SHPP',b'SHPS',b'SHPI')
                    counts['unresolved']+=int(unresolved)
                    with target.open('xb') as f:f.write(data)
                    counts['files']+=1
                    record(chain=chain,kind='unresolved' if unresolved else 'leaf_unverified',path=str(target.relative_to(root)),layers=layers,stored_size=len(original),size=len(data),sha256=hashlib.sha256(data).hexdigest())
                except Exception as e:
                    counts['errors']+=1
                    record(chain=chain,kind='error',error=str(e))
                    if not target.exists():
                        with target.open('xb') as f:f.write(original)
            for i,(name,reader) in enumerate(list(mounted.items())):
                try:walk(reader(),root/(f'{i:06d}_'+safe(Path(name).name)),[{'name':name,'index':i}])
                except Exception as e:counts['errors']+=1;record(chain=[{'name':name}],kind='error',error=str(e))
        status.set('Extraction finished: '+str(counts))
        messagebox.showinfo('Recursive extraction (partial format support)',str(root)+'\n'+str(counts)+'\nUnverified leaves may contain additional layers.',parent=dlg)
    def back():
        if history:
            items,label=history.pop();show(items);status.set(label)
    def inspect_entry():
        selected=listing.curselection()
        if not selected:return
        name=listing.get(selected[0])
        try:
            data=sources[name]()
            messagebox.showinfo('Entry information',f'{name}\nStored size: {len(data):,} bytes\nHeader: {data[:32].hex(" ")}\nRefPack: {data.startswith(bytes.fromhex("10fb"))}',parent=dlg)
        except Exception as e:messagebox.showerror('Entry information',str(e),parent=dlg)
    def decode_selected():
        selected=listing.curselection()
        if not selected:return
        name=listing.get(selected[0])
        try:
            data,consumed=decode_refpack(sources[name]())
            p=filedialog.asksaveasfilename(parent=dlg,initialfile=Path(name).name+'.decoded')
            if not p:return
            with Path(p).open('xb') as f:f.write(data)
            status.set(f'RefPack decoded {consumed:,} stored bytes to {len(data):,} bytes')
        except Exception as e:messagebox.showerror('RefPack decode',str(e),parent=dlg)
    def export():
        selected=listing.curselection()
        if not selected:return
        name=listing.get(selected[0])
        p=filedialog.asksaveasfilename(parent=dlg,initialfile=safe_component(name.rsplit('/',1)[-1]),defaultextension=Path(name).suffix)
        if not p:return
        try:
            target=Path(p)
            if target.exists():raise ValueError('Choose a new filename; existing files are protected')
            data=sources[name]()
            with target.open('xb') as f:f.write(data)
            status.set(f'Exported {len(data):,} bytes from {name}')
        except Exception as e:messagebox.showerror('Archive export',str(e),parent=dlg)
    toolbar=tk.Frame(dlg)
    toolbar.pack(side='top',fill='x',before=browser,padx=4,pady=4)
    actions=[('Open BIN/CUE',open_disc),('Verify built-in FileList',verify_filelist),('Open extracted directory',open_dir),('Add BIG / PUP / PSH files',open_big),('Add exported images',add_images),('Mounted assets',root_view),('Remove mounted asset',remove_mount),('Preview image',preview_image),('Raw texture layout',raw_layout),('Texture window',window_inspector),('Inspect STP',stp_inspector),('STP blend preview',blend_inspector),('Texture layers',layer_compositor),('Native VRAM',vram_inspector),('Model inventory CSV',model_inventory),('.psh texture finder / viewer',psh_texture_finder),('Browse selected',browse_selected),('Back',back),('Inspect entry',inspect_entry),('Export stored entry',export),('Decode RefPack',decode_selected)]
    # Keep primary navigation visible; group the remaining tools in menus.
    groups=[('Open',actions[:5]),('Navigate',[actions[i] for i in (5,6,16,17)]),
            ('Preview',actions[7:16]+[('Indexed PNG atlas',lambda:open_indexed_atlas(dlg,model_preview)),('RAM texture diagnostics',lambda:open_gpu_inspector(dlg))]),('Entry tools',actions[18:]+[('Search expanded Filelist',search_filelist),('Extract selected raw',raw_batch),('Extract selected recursively (raw)',lambda:raw_batch(recursive=True)),('Extract all mounted raw',lambda:raw_batch(True)),('Extract all mounted recursively (raw)',lambda:raw_batch(True,True))])]
    for title,entries in groups:
        menu=tk.Menu(toolbar,tearoff=False)
        for label,fn in entries:menu.add_command(label=label,command=fn)
        ttk.Menubutton(toolbar,text=title,menu=menu).pack(side='left',padx=round(3*scale))
    ttk.Button(toolbar,text='Back',command=back).pack(side='left',padx=round(3*scale))
    ttk.Button(toolbar,text='Extract game structure',command=extract_game).pack(side='left',padx=round(3*scale))
    ttk.Button(toolbar,text='Extract all mounted',command=extract_all).pack(side='left',padx=round(3*scale))
    listing.bind('<Double-Button-1>',lambda event:browse_selected())



def pup_palette_image(raw, params):
    """Experimental native PUP mask recolouring; mask order not runtime verified."""
    import struct
    if len(raw)<0x550 or raw[0x310:0x314]!=b'SHPP' or raw[0]>3:
        raise ValueError("Expected decompressed original PUP")
    w,h=struct.unpack_from('<HH',raw,0x334)
    offset=0x350+w*h
    if not w or not h or offset+512!=len(raw):raise ValueError("Invalid PUP bounds")
    masks=[raw[0x10+i*256:0x110+i*256] for i in range(raw[0])]
    if any(v not in (0,255) for m in masks for v in m):raise ValueError("Invalid PUP masks")
    pal=list(struct.unpack_from('<256H',raw,offset))
    def bright(c,p):
        if p<128:return c*(p+((p*(128-p))>>8))>>7
        d=p-128;p-=(d*(128-d))>>8
        return min(255,(c*(255-p)+(p-128)*255)>>7)
    def lum(v):return sum(k*(((v>>s)&31)<<3) for k,s in zip((29,60,11),(0,5,10)))//100
    if params is not None:
        if len(params)!=len(masks):raise ValueError("Mask count mismatch")
        forward=[bright(128,p) for p in range(256)]
        for mask,param in zip(masks,params):
            ids=[i for i,v in enumerate(mask) if v and pal[i]]
            if not ids:continue
            avg=sum(lum(pal[i]) for i in ids)//len(ids)
            inverse=min(range(256),key=lambda p:(abs(forward[p]-avg),-p))
            for i in ids:
                l=lum(pal[i])+128-inverse
                if not 0<=l<256:l=255
                rgb=[bright(v*l//255,param[3]) for v in param[:3]]
                pal[i]=(pal[i]&0x8000)|(sum((v>>3)<<s for v,s in zip(rgb,(0,5,10))) or 0x421)
    pixels=raw[0x340:0x340+w*h]
    colors=[bytes([*((((v>>s)&31)*255//31) for s in (0,5,10)),255 if v else 0]) for v in pal]
    return Image.frombytes('RGBA',(w,h),b''.join(colors[i] for i in pixels))

def decode_reference_psh_atlas(raw):
    import struct
    if raw[:4]!=b'SHPP' or len(raw)<16:raise ValueError("Invalid reference PSH")
    count=struct.unpack_from('<I',raw,8)[0]
    if count!=11:raise ValueError("Unexpected reference atlas directory")
    atlas=Image.new('RGBA',(256,256))
    occupied=set()
    for i in range(count):
        name,o=struct.unpack_from('<4sI',raw,16+i*8)
        if o+16>len(raw):raise ValueError("Invalid PSH offset")
        size=int.from_bytes(raw[o+1:o+4],'little')
        w,h=struct.unpack_from('<HH',raw,o+4)
        x,y=struct.unpack_from('<HH',raw,o+12);x*=2
        p=o+size
        if not w or not h or x+w>256 or y+h>256 or p+528>len(raw):raise ValueError("Invalid atlas region")
        pixels,_=decode_refpack(raw[o+16:p])
        if len(pixels)!=w*h or raw[p]!=0x23:raise ValueError("Invalid PSH pixels or palette")
        palette=struct.unpack_from('<256H',raw,p+16)
        colors=[bytes([*((v>>shift&31)*255//31 for shift in (0,5,10)),255 if v else 0]) for v in palette]
        region={(a,b) for a in range(x,x+w) for b in range(y,y+h)}
        if occupied&region:raise ValueError("Overlapping atlas regions")
        occupied.update(region)
        atlas.paste(Image.frombytes('RGBA',(w,h),b''.join(colors[v] for v in pixels)),(x,y))
    return atlas

def export_native_v3o_candidate(raw, target, atlas=False):
    """Decode original local-space geometry; skeletal transforms are not reconstructed."""
    import struct
    def u16(p):return struct.unpack_from('<H',raw,p)[0]
    def u32(p):return struct.unpack_from('<I',raw,p)[0]
    groups=u16(2);nt=u16(4);nq=u16(6);nv=u16(8)
    if not 1<=groups<=64 or not 1<=nv<=4096:raise ValueError("Unsupported V3O header")
    vertices=[];owners=[]
    for g in range(groups):
        count,offset,normal=struct.unpack_from('<III',raw,0x38+12*g)
        if count>nv or offset+8*count>len(raw):raise ValueError("Invalid V3O vertices")
        for i in range(count):
            vertices.append(struct.unpack_from('<3h',raw,offset+8*i));owners.append(g)
    if len(vertices)!=nv:raise ValueError("V3O vertex count mismatch")
    start=u32(0x18);tri=u32(0x1c);quad=u32(0x24)
    if not start or not tri or tri>len(raw):raise ValueError("Invalid V3O packet offsets")
    polygons=[]
    def packet(ids,p,n,order):
        if any(i>=nv for i in ids) or p+4+12*n>len(raw):raise ValueError("Invalid V3O polygon")
        page=u16(p+4+12+10)
        if page not in (0xb8,0xb9):raise ValueError("Unsupported body texture page")
        uv=[((raw[p+4+12*i+8]+(128 if page==0xb9 else 0)+.5)/256,1-(raw[p+4+12*i+9]+.5)/256) for i in range(n)]
        polygons.append((ids,[uv[i] for i in order]))
    for i in range(nq+nt):
        n=4 if i<nq else 3
        indices=struct.unpack_from('<4H',raw,start+8*i)[:n]
        if any(v%4 for v in indices):raise ValueError("Unsupported V3O index encoding")
        packet([v//4 for v in indices],quad+52*i if n==4 else tri+40*(i-nq),n,range(n))
    end=quad if nq else tri
    extra=start+8*(nq+nt)
    if end<extra or (end-extra)%8:raise ValueError("Invalid secondary index table")
    for i,p in enumerate(range(extra,end,8)):
        ids=struct.unpack_from('<4H',raw,p)
        if ids[3]!=0xcdcd:raise ValueError("Unsupported secondary index record")
        packet(list(ids[:3]),tri+40*(nt+i),3,(1,0,2))
    with Path(target).open('w',encoding='ascii') as f:
        f.write('# Original V3O local-space candidate; unresolved skeleton\n')
        if atlas:f.write('mtllib body.mtl\nusemtl reference_atlas\n')
        for x,y,z in vertices:f.write(f'v {z} {x} {y}\n')
        for ids,uv in polygons:
            for u,v in uv:f.write(f'vt {u} {v}\n')
        k=1
        for ids,uv in polygons:
            f.write(f'g group_{owners[ids[0]]}\n')
            order=(0,1,3,2) if len(ids)==4 else range(3)
            f.write('f '+' '.join(f'{ids[i]+1}/{k+i}' for i in order)+'\n')
            k+=len(ids)
    return len(vertices),len(polygons)

def stationary_reference_preview(parent, appearance_source=None):
    """Open an exported stationary reference without modifying the save."""
    import tempfile, zipfile
    p=filedialog.askopenfilename(parent=parent,title="Open stationary reference package",filetypes=[("Reference ZIP","*.zip")])
    if not p:return
    try:
        with zipfile.ZipFile(p) as archive:
            required=("body.obj","body.mtl","atlas.png")
            members={}
            for name in required:
                matches=[i for i in archive.infolist() if not i.is_dir() and i.filename.replace("\\","/").split("/")[-1]==name]
                if len(matches)!=1 or matches[0].file_size>16*1024*1024:
                    raise ValueError("Missing, duplicate or oversized reference file: "+name)
                members[name]=archive.read(matches[0])
        folder=tempfile.TemporaryDirectory(prefix="wcw_reference_")
        for name,content in members.items():
            (Path(folder.name)/name).write_bytes(content)
        # Retain assets for the lifetime of the parent window.
        if not hasattr(parent,"_wcw_reference_folders"):
            parent._wcw_reference_folders=[]
        parent._wcw_reference_folders.append(folder)
        model_preview(parent,str(Path(folder.name)/"body.obj"),appearance_source)
    except (OSError,ValueError,zipfile.BadZipFile) as e:
        messagebox.showerror("Stationary reference",str(e),parent=parent)

def native_body_preview(parent, appearance_source=None):
    import tempfile,struct
    p=filedialog.askopenfilename(parent=parent,title="Select original MOD3D.BIG",filetypes=[("BIG archive","*.big")])
    if not p:return
    try:
        blob=Path(p).read_bytes()
        entries={n:(o,z) for n,o,z in big_entries(blob,occurrences=True) if n.lower().startswith('caw') and n.lower().endswith('.v3o')}
        if not entries:raise ValueError("No CAW V3O models found")
    except (OSError,ValueError) as e:messagebox.showerror("Original body",str(e),parent=parent);return
    dlg=compact_dialog(parent);dlg.title("Original CAW body — local-space diagnostic")
    tk.Label(dlg,text="Original geometry and candidate UVs; skeletal pose and atlas assembly unresolved.").pack()
    choice=ttk.Combobox(dlg,state='readonly',values=sorted(entries));choice.current(0);choice.pack()
    def open_body():
        try:
            o,z=entries[choice.get()];raw=blob[o:o+z]
            if raw[:2]==bytes((16,251)):raw=decode_refpack(raw)[0]
            with tempfile.TemporaryDirectory() as folder:
                target=Path(folder)/'body.obj'
                reference=next((blob[o:o+z] for n,o,z in big_entries(blob,occurrences=True) if n.lower()=='caw_test.psh'),None)
                if reference is None:raise ValueError("Original CAW reference atlas missing")
                decode_reference_psh_atlas(reference).save(Path(folder)/'atlas.png')
                (Path(folder)/'body.mtl').write_text('newmtl reference_atlas\nmap_Kd atlas.png\n',encoding='ascii')
                export_native_v3o_candidate(raw,target,atlas=True)
                model_preview(parent,str(target),appearance_source)
        except (ValueError,OSError,struct.error) as e:messagebox.showerror("Original body",str(e),parent=dlg)
    tk.Button(dlg,text="Preview original body",command=open_body).pack()

def model_preview(parent, path=None, appearance_source=None):
    """Read-only viewer for locally reconstructed Wavefront OBJ geometry."""
    import math
    if path is None:path=filedialog.askopenfilename(parent=parent,filetypes=[("Wavefront OBJ","*.obj")])
    if not path:return
    vertices=[]; faces=[]; face_groups=[]; group='Ungrouped'; uv=[]; materials={}; face_uv=[]; active=None; libraries=[]; material_paths={}
    try:
        with open(path,encoding="utf-8") as f:
            for line in f:
                p=line.split()
                if not p:continue
                if p[0]=="v":
                    v=tuple(map(float,p[1:4]))
                    if len(v)!=3 or not all(math.isfinite(x) for x in v):raise ValueError("Invalid vertex")
                    vertices.append(v)
                elif p[0]=="vt":
                    t=tuple(map(float,p[1:3]))
                    if len(t)!=2 or not all(math.isfinite(x) for x in t):raise ValueError("Invalid UV")
                    uv.append(t)
                elif p[0] in ("g","o"):group=" ".join(p[1:]) or "Ungrouped"
                elif p[0]=="mtllib":libraries.append(" ".join(p[1:]))
                elif p[0]=="usemtl":active=" ".join(p[1:])
                elif p[0]=="f":
                    ids=[int(x.split("/")[0]) for x in p[1:]]
                    if any(i==0 for i in ids):raise ValueError("Invalid OBJ index")
                    ids=[i-1 if i>0 else len(vertices)+i for i in ids]
                    if len(ids)>=3:
                        faces.append(ids);face_groups.append(group)
                        ti=[]
                        for token in p[1:]:
                            fields=token.split("/")
                            n=int(fields[1]) if len(fields)>1 and fields[1] else 0
                            ti.append(n-1 if n>0 else len(uv)+n if n<0 else -1)
                        face_uv.append((ti,active))
        folder=Path(path).resolve().parent
        def local(name):
            q=(folder/name).resolve()
            if not q.is_relative_to(folder):raise ValueError("Material path outside model directory")
            return q
        for library in libraries:
            name=None
            with local(library).open(encoding="utf-8") as f:
                for line in f:
                    p=line.split()
                    if not p:continue
                    if p[0]=="newmtl":name=" ".join(p[1:])
                    elif p[0]=="map_Kd" and name:
                        texture_path=local(" ".join(p[1:]))
                        if name in material_paths and material_paths[name]!=texture_path:
                            raise ValueError(f"Ambiguous material {name}: {material_paths[name]} vs {texture_path}")
                        material_paths[name]=texture_path
                        with Image.open(texture_path) as im:
                            materials[name]=im.convert("RGBA")
        if not vertices or not faces or any(i<0 or i>=len(vertices) for face in faces for i in face):
            raise ValueError("Missing geometry or invalid face indices")
        if len(vertices)>100000 or len(faces)>30000:raise ValueError("Preview limit exceeded")
        lo=[min(v[i] for v in vertices) for i in range(3)]
        hi=[max(v[i] for v in vertices) for i in range(3)]
        span=max(b-a for a,b in zip(lo,hi))
        if not span:raise ValueError("Degenerate geometry")
        original_vertices=tuple(vertices)
        vertices=[tuple((v[i]-(lo[i]+hi[i])/2)/span for i in range(3)) for v in vertices]
    except (OSError,ValueError,IndexError) as e:
        messagebox.showerror("Model preview",str(e),parent=parent);return
    win=managed_window(parent,hide_root=True);win.title("CAW — read-only model preview");configure_editor_window(win)
    tk.Label(win,text=f"{len(vertices)} vertices | {len(faces)} polygons | Local OBJ; not linked to CAW slot").pack()
    tk.Label(win,text="Drag: rotate | Right drag: pan | Wheel: zoom | Textured / solid / wireframe").pack()
    controls=tk.Frame(win);controls.pack()
    canvas=tk.Canvas(win,bg="#20252b",highlightthickness=0);canvas.pack(fill="both",expand=True)
    mode_button=tk.Menubutton(controls,text='Window mode',menu=install_window_modes(win,canvas),relief='raised')
    mode_button.pack(side='left')
    export_materials=dict(materials)
    def export_model_package():
        folder=filedialog.askdirectory(parent=win,title='Choose destination for OBJ / MTL / atlas package')
        if not folder:return
        try:
            root=export_preview_package(folder,original_vertices,faces,face_groups,uv,face_uv,export_materials)
            messagebox.showinfo('Model export',f'Exported original geometry and textures to:\n{root}',parent=win)
        except (OSError,ValueError) as exc:messagebox.showerror('Model export',str(exc),parent=win)
    tk.Button(controls,text='Export original OBJ / MTL / PNG',command=export_model_package).pack(side='left')
    state=[0.0,0.0,1.0,0.0,0.0,0.0];last=[0,0]
    roll=tk.DoubleVar(value=0); show_grid=tk.BooleanVar(value=True); show_axes=tk.BooleanVar(value=True)
    camera_vars=[tk.DoubleVar(value=0),tk.DoubleVar(value=0),tk.DoubleVar(value=1),roll,tk.DoubleVar(value=0),tk.DoubleVar(value=0),tk.DoubleVar(value=0)]
    wire=tk.BooleanVar(value=False);flip=tk.BooleanVar(value=True)
    textured=tk.BooleanVar(value=bool(materials));palette=tk.StringVar(value='Original materials')
    isolate=tk.BooleanVar(value=False); wrap_uv=tk.BooleanVar(value=False)
    overrides={};group_lighting={}
    native_vram=PSXTextureVRAM();native_bindings={};native_pages={}
    polygon_bindings={};polygon_pages={};polygon_uv={};polygon_colors={}
    use_native=tk.BooleanVar(value=True)
    texture_multiplier=tk.DoubleVar(value=1)
    texture_filter=tk.StringVar(value='Bicubic')
    texture_cache={}
    texture_cache_bytes=0
    texture_bar=tk.Frame(win);texture_bar.pack(fill='x')
    tk.Label(texture_bar,text='Texture resolution').pack(side='left')
    tk.Scale(texture_bar,from_=1,to=16,resolution=.5,orient='horizontal',variable=texture_multiplier,length=220).pack(side='left')
    for preset in (1,2,4,8,12,16):
        tk.Button(texture_bar,text=f'{preset}x',command=lambda n=preset:texture_multiplier.set(n)).pack(side='left')
    tk.OptionMenu(texture_bar,texture_filter,'Nearest neighbour','Bilinear','Bicubic','Lanczos').pack(side='left')
    tk.Button(texture_bar,text='Apply',command=lambda:draw()).pack(side='left')
    def active_texture(mat,fi=None):
        nonlocal texture_cache_bytes
        if use_native.get() and fi in polygon_pages:source=polygon_pages[fi]
        else:source=native_pages.get(mat,materials.get(mat)) if use_native.get() else materials.get(mat)
        factor=texture_multiplier.get()
        if source is None or factor==1:return source
        key=(id(source),factor,texture_filter.get())
        if key in texture_cache:return texture_cache[key][1]
        from PIL import Image
        mode={'Nearest neighbour':Image.Resampling.NEAREST,'Bilinear':Image.Resampling.BILINEAR,'Bicubic':Image.Resampling.BICUBIC,'Lanczos':Image.Resampling.LANCZOS}[texture_filter.get()]
        size=tuple(max(1,round(n*factor)) for n in source.size)
        cost=size[0]*size[1]*4
        if cost>128*1024*1024:return source
        while texture_cache and texture_cache_bytes+cost>128*1024*1024:
            _,(_,_,used)=texture_cache.popitem()
            texture_cache_bytes-=used
        result=source.resize(size,mode)
        texture_cache[key]=(source,result,cost)
        texture_cache_bytes+=cost
        return result
    def rebuild_native():
        native_pages.clear();polygon_pages.clear()
        for fi,(tp,cl,window) in polygon_bindings.items():polygon_pages[fi]=native_vram.page(tp,cl,window)
        for mat,(tp,cl,window) in native_bindings.items():native_pages[mat]=native_vram.page(tp,cl,window)

    pixel_faces=[]; info=tk.StringVar(value='Ctrl-click a rendered pixel to inspect its polygon')
    photo=None; rendered=None; display_size=(1,1)
    quality=tk.StringVar(value='Balanced')
    backend=tk.StringVar(value='Automatic')
    workers=tk.StringVar(value='Auto')
    import ctypes as C
    class CpuVertex(C.Structure):
        _fields_=[(n,C.c_float) for n in ('x','y','z','u','v')]
    class CpuTriangle(C.Structure):
        _fields_=[('a',CpuVertex),('b',CpuVertex),('c',CpuVertex),('texture',C.POINTER(C.c_uint8))]+[(n,C.c_int) for n in ('tw','th','face','wrap')]
    cpu_draw=None
    simd=tk.StringVar(value='Automatic')
    simd_modes={'Automatic':0}
    simd_set=simd_get=None
    for dll_path in (RESOURCE_DIR/'wcw_raster.dll',Path(sys.executable).resolve().parent/'wcw_raster.dll',Path(__file__).resolve().parent.parent/'wcw_raster.dll'):
        if not dll_path.is_file():continue
        try:
            cpu_library=C.CDLL(str(dll_path))
            cpu_draw=cpu_library.wcw_raster
            if hasattr(cpu_library,'wcw_raster_shutdown'):
                import atexit
                shutdown=cpu_library.wcw_raster_shutdown
                shutdown.argtypes=[]
                shutdown.restype=None
                atexit.register(shutdown)
            cpu_draw.argtypes=[C.c_int,C.c_int,C.POINTER(C.c_uint8),C.POINTER(C.c_float),C.POINTER(C.c_int32),C.POINTER(CpuTriangle),C.c_int,C.c_int]
            cpu_draw.restype=C.c_int
            if all(hasattr(cpu_library,n) for n in ('wcw_raster_capabilities','wcw_raster_set_mode','wcw_raster_get_mode')):
                caps=cpu_library.wcw_raster_capabilities
                caps.argtypes=[];caps.restype=C.c_int
                simd_set=cpu_library.wcw_raster_set_mode
                simd_set.argtypes=[C.c_int];simd_set.restype=C.c_int
                simd_get=cpu_library.wcw_raster_get_mode
                simd_get.argtypes=[];simd_get.restype=C.c_int
                supported=caps()
                simd_modes.update({name:bit for name,bit in [('Scalar',1),('SSE',2),('AVX2',4)] if supported&bit})
            break
        except (OSError,AttributeError):cpu_draw=None
    active_backend='Python'
    native_buffers={}
    tuning={}
    native_worker_count=0
    from collections import OrderedDict
    native_texture_cache=OrderedDict()
    native_texture_bytes=0
    def native_texture(tex):
        nonlocal native_texture_bytes
        key=id(tex)
        if key in native_texture_cache:
            native_texture_cache.move_to_end(key)
            return native_texture_cache[key]
        raw=tex.convert('RGBA').tobytes()
        entry=(tex,(C.c_uint8*len(raw)).from_buffer_copy(raw))
        cost=len(raw)
        budget=128*1024*1024
        if cost<=budget:
            while native_texture_cache and native_texture_bytes+cost>budget:
                _,old=native_texture_cache.popitem(last=False)
                native_texture_bytes-=len(old[1])
            native_texture_cache[key]=entry
            native_texture_bytes+=cost
        return entry
    from vulkan_session import VulkanSession
    from vulkan_dll import VulkanDLLSession
    from vulkan_mesh import export_mesh, export_lines
    from vulkan_camera import camera_matrix
    import tempfile
    gpu_filter=tk.StringVar(value='Nearest')
    gpu_transport=tk.StringVar(value='DLL preferred')
    gpu_vsync=tk.BooleanVar(value=True)
    gpu_frames=tk.StringVar(value='2')
    fps_limit=tk.StringVar(value='Unlimited')
    continuous_render=tk.BooleanVar(value=False)
    continuous_job=[None]
    last_completion=[None]
    last_draw_start=[0.0]
    cap_job=[None]
    gpu_dll_error=''
    gpu_state={}
    gpu_geometry_cache={}
    gpu_failed=False
    gpu_error='Not tested'
    gpu_completed=0
    gpu_profile={}
    gpu_profile_samples=[]
    force_gpu=tk.BooleanVar(value=False)
    gpu_exe=next((p for p in (RESOURCE_DIR/'vulkan'/'WCWCAWRender.exe',Path(sys.executable).resolve().parent/'vulkan'/'WCWCAWRender.exe') if p.is_file()),None)
    gpu_dll=next((p for p in (RESOURCE_DIR/'vulkan'/'WCWVulkanRenderer.dll',Path(sys.executable).resolve().parent/'vulkan'/'WCWVulkanRenderer.dll') if p.is_file()),None)
    def close_gpu():
        session=gpu_state.pop('session',None)
        folder=gpu_state.pop('folder',None)
        try:
            if session is not None:session.close()
        finally:
            if folder is not None:folder.cleanup()
            gpu_state.clear()
    def gpu_frame(w,h,ratio,background):
        nonlocal gpu_error
        if backend.get()!='Vulkan GPU' or gpu_failed:return None
        if gpu_exe is None and gpu_dll is None:
            gpu_error='Vulkan renderer not found';return None
        gpu_error='Preparing Vulkan frame'
        if any(c[3]!=255 for colors in polygon_colors.values() for c in colors):
            gpu_error='Unsupported polygon vertex alpha';return None
        if any(v[0][3]!=255 for v in overrides.values()):
            gpu_error='Unsupported material alpha';return None
        gw,gh=min(w,4096),min(h,4096)
        filtering='linear' if gpu_filter.get()=='Bilinear' else 'nearest'
        repeat=wrap_uv.get()
        transport=gpu_transport.get()
        direct=transport=='Direct (experimental)'
        # Cache prepared geometry independently of camera and viewport state.
        # Snapshot mutable editor settings; texture objects are retained by the cache.
        signature=(transport,wire.get(),textured.get(),palette.get(),isolate.get(),
                   show_grid.get(),show_axes.get(),flip.get(),use_native.get(),
                   texture_multiplier.get(),texture_filter.get(),
                   repr(overrides),repr(group_lighting),repr(polygon_uv),repr(polygon_colors),
                   tuple((k,id(v)) for k,v in materials.items()),
                   tuple((k,id(v)) for k,v in native_pages.items()),
                   tuple((k,id(v)) for k,v in polygon_pages.items()))
        cached=gpu_geometry_cache.get('entry')
        if cached is not None and cached[0]==signature:
            _,triangles,face_ids,effects,geometry_key,camera_vertices,segments=cached
        else:
            direct_wire=wire.get() and gpu_transport.get()=='Direct (experimental)'
            material_variants={}
            triangles=[];face_ids=[];effects=[];segments=[]
            selected=palette.get();isolated=isolate.get()
            def transform_uv(u,v,rotation,mu,mv):
                sv=1-v
                if mu:u=1-u
                if mv:sv=1-sv
                angle=math.radians(rotation);rc,rs=math.cos(angle),math.sin(angle)
                return .5+(u-.5)*rc-(sv-.5)*rs,1-(.5+(u-.5)*rs+(sv-.5)*rc)
            for fi,(face,(ti,mat)) in enumerate(zip(faces,face_uv)):
                if isolated and selected!='Original materials' and mat!=selected:continue
                if direct_wire:continue
                tex=active_texture(mat,fi) if textured.get() else None
                for j in range(1,len(face)-1):
                    corners=(0,j,j+1)
                    valid=tex is not None and (fi in polygon_uv or all(0<=ti[k]<len(uv) for k in corners))
                    vs=tuple(tuple(vertices[face[k]]) + (tuple(polygon_uv[fi][k] if fi in polygon_uv else uv[ti[k]]) if valid else (0., 0.)) for k in corners)
                    rgba,rotation,mu,mv,brightness=overrides.get(mat,((255,255,255,255),0,False,False,100))
                    if valid:
                        transformed=[]
                        for vertex in vs:
                            u,v=transform_uv(vertex[3],vertex[4],rotation,mu,mv)
                            transformed.append(vertex[:3]+(u,v))
                        vs=tuple(transformed)
                    colors=polygon_colors.get(fi)
                    if colors:
                        vs=tuple(v+tuple(colors[k]) for v,k in zip(vs,corners))
                    source=tex if valid else None
                    light=group_lighting.get(face_groups[fi],(100,100,100,100))
                    # CPU applies body lighting after corner modulation; preserve that order via fallback.
                    if colors and tuple(light)!=(100,100,100,100):
                        gpu_error=f'Polygon {fi}: combined corner colours and body lighting unsupported';return None
                    if not valid:rgba=(255,255,255,255);brightness=100
                    variant=(id(source),tuple(rgba),brightness,tuple(light))
                    if variant not in material_variants:
                        material_variants[variant]=source
                    triangles.append((vs,source));face_ids.append(fi)
                    effects.append(variant)
            if direct and (direct_wire or show_grid.get() or show_axes.get()):
                # Static world-space guide geometry, uploaded with the model.
                fy=-1 if flip.get() else 1
                floor=min(fy*v[1] for v in vertices)
                def guide_segment(a,b,rgb,width):
                    segments.append((tuple((p[0],p[1]*fy,p[2],.5,.5) for p in (a,b)),tuple(rgb)))
                if direct_wire:
                    seen=set()
                    for fi,(face,(_,mat)) in enumerate(zip(faces,face_uv)):
                        if isolated and selected!='Original materials' and mat!=selected:continue
                        for a,b in zip(face,face[1:]+face[:1]):
                            edge=tuple(sorted((a,b)))
                            if a==b or edge in seen:continue
                            seen.add(edge)
                            p,q=vertices[a],vertices[b]
                            guide_segment((p[0],p[1]*fy,p[2]),(q[0],q[1]*fy,q[2]),(185,205,220,255),.002)
                if show_grid.get():
                    for i in range(-10,11):
                        q=i/10
                        color=(72,82,92,255) if i%5==0 else (52,61,70,255)
                        guide_segment((q,floor,-1),(q,floor,1),color,.0015)
                        guide_segment((-1,floor,q),(1,floor,q),color,.0015)
                if show_axes.get():
                    for axis,color in enumerate(((239,83,80,255),(102,187,106,255),(66,165,245,255))):
                        a=(0.,floor,0.)
                        for sign in (-1,1):
                            b=list(a);b[axis]+=sign*.65
                            # Crossed ribbons avoid optional Vulkan wideLines support.
                            # Four times the previous nominal world-space width.
                            for perpendicular in range(3):
                                if perpendicular==axis:continue
                                corners=[]
                                for point,offset in ((a,-.008),(a,.008),(b,.008),(b,-.008)):
                                    p=list(point);p[perpendicular]+=offset
                                    corners.append((*p,.5,.5))
                                for ids in ((0,1,2),(0,2,3)):
                                    triangles.append((tuple(corners[k] for k in ids),None))
                                    face_ids.append(-1)
                                    effects.append(('guide',color,100,(100,100,100,100)))
            geometry_key=object()
            camera_vertices=list(vertices)+[v[:3] for vs,_ in segments for v in vs]+[v[:3] for (vs,_),effect in zip(triangles,effects) if effect[0]=='guide' for v in vs] if direct else vertices
            gpu_geometry_cache['entry']=(signature,triangles,face_ids,effects,geometry_key,camera_vertices,segments)
        hwnd=canvas.winfo_id() if direct else None
        viewport=(canvas.winfo_width(),canvas.winfo_height()) if direct else None
        vsync=gpu_vsync.get()
        frames=int(gpu_frames.get())
        key=(gw,gh,filtering,repeat,transport,hwnd,viewport,vsync,frames,geometry_key)
        yaw,pitch,zoom,px,py,pz=state
        zx,zy=depth_pan(yaw,pitch,pz)
        matrix=camera_matrix(camera_vertices,yaw,pitch,zoom,(px+zx)*ratio,(py+zy)*ratio,roll.get(),flip.get(),w,h)
        def work():
            nonlocal gpu_dll_error
            if gpu_state.get('key')!=key:
                close_gpu()
                folder=tempfile.TemporaryDirectory()
                gpu_state['folder']=folder
                try:
                    mesh=Path(folder.name)/'mesh.wcm';atlas=Path(folder.name)/'atlas.rgba'
                    converted={}
                    prepared=[]
                    for (vs,source),effect in zip(triangles,effects):
                        _,rgba,brightness,light=effect
                        if effect not in converted:
                            if effect[0]=='guide':
                                converted[effect]=Image.new('RGBA',(1,1),rgba)
                            elif rgba==(255,255,255,255) and brightness==100 and light==(100,100,100,100):
                                converted[effect]=source
                            else:
                                base=source.convert('RGBA') if source is not None else Image.new('RGBA',(1,1),(133,151,168,255))
                                lut=[min(255,round(min(255,round(n*rgba[k]/255*brightness/100))*light[k]*light[3]/10000)) for k in range(3) for n in range(256)]+list(range(256))
                                converted[effect]=base.point(lut)
                        prepared.append((vs,converted[effect]))
                    line_mesh=Path(folder.name)/'lines.wcl';line_atlas=Path(folder.name)/'lines.rgba'
                    if segments:
                        colors={rgb:Image.new('RGBA',(1,1),rgb) for rgb in set(rgb for _,rgb in segments)}
                        export_lines([(vs,colors[rgb]) for vs,rgb in segments],line_mesh,line_atlas)
                    if prepared:
                        export_mesh(prepared,mesh,atlas,repeat=repeat)
                    elif segments:
                        mesh,atlas=line_mesh,line_atlas
                    else:
                        raise RuntimeError('No visible geometry')
                    session=None
                    gpu_dll_error=''
                    if transport!='EXE only' and gpu_dll is not None:
                        try:session=VulkanDLLSession(gpu_dll,mesh,atlas,width=gw,height=gh,filtering=filtering,window=hwnd,vsync=vsync,frames=frames)
                        except Exception as exc:gpu_dll_error=str(exc)
                    if session is not None and segments and prepared:
                        try:session.attach_lines(line_mesh,line_atlas)
                        except BaseException:
                            session.close()
                            raise
                    if session is None:
                        if transport in ('DLL only','Direct (experimental)'):raise RuntimeError(gpu_dll_error or 'Vulkan DLL missing')
                        if gpu_exe is None:raise RuntimeError(gpu_dll_error or 'Vulkan EXE missing')
                        session=VulkanSession(gpu_exe,mesh,atlas,width=gw,height=gh,filtering=filtering)
                except BaseException:
                    close_gpu()
                    raise
                gpu_state.update(key=key,session=session,textures=triangles)
            session=gpu_state['session']
            fw,fh,raw=session.render(matrix)
            profile=dict(session.last_timing)
            if direct:
                gpu_state['profile']=profile
                gpu_state.pop('pick_matrix',None)
                return None,[],0,session.gpu
            composite_start=time.perf_counter()
            gpu_state.update(pick_matrix=matrix,face_ids=tuple(face_ids))
            layer=Image.frombytes('RGBA',(fw,fh),raw)
            if layer.size!=background.size:layer=layer.resize(background.size,Image.Resampling.BILINEAR)
            composed=Image.alpha_composite(background,layer)
            profile['composite_ms']=(time.perf_counter()-composite_start)*1000
            gpu_state['profile']=profile
            return composed,[],0,session.gpu
        return work
    def native_frame(image,points,w,h):
        if cpu_draw is None or backend.get()=='Python' or w>8192 or h>8192:return None
        if overrides or polygon_colors or any(tuple(v)!=(100,100,100,100) for v in group_lighting.values()):return None
        triangles=[];buffers={}
        selected=palette.get();isolated=isolate.get();repeat=int(wrap_uv.get())
        for fi,(face,(ti,mat)) in enumerate(zip(faces,face_uv)):
            if isolated and selected!='Original materials' and mat!=selected:continue
            tex=active_texture(mat,fi) if textured.get() else None
            for j in range(1,len(face)-1):
                corners=(0,j,j+1)
                valid=tex is not None and (fi in polygon_uv or all(0<=ti[k]<len(uv) for k in corners))
                ptr=None;tw=th=0
                if valid:
                    key=id(tex)
                    if key not in buffers:
                        buffers[key]=native_texture(tex)
                    ptr=buffers[key][1];tw,th=tex.size
                vs=[CpuVertex(*points[face[k]],*(polygon_uv[fi][k] if fi in polygon_uv else uv[ti[k]]) if valid else (0.,0.)) for k in corners]
                triangles.append(CpuTriangle(*vs,ptr,tw,th,fi,repeat))
        mode=simd_modes[simd.get()]
        threads=0 if workers.get()=='Auto' else int(workers.get())
        background=image.tobytes()
        ts=(CpuTriangle*len(triangles))(*triangles)
        requested=(mode,threads)
        def work():
            nonlocal native_worker_count
            # Keep texture storage alive for the entire native call.
            keepalive=buffers
            n=w*h
            if native_buffers.get('size')!=(w,h):
                native_buffers.clear()
                native_buffers.update(size=(w,h),rgba=(C.c_uint8*(n*4))(),
                                      depth=(C.c_float*n)(),picking=(C.c_int32*n)(),
                                      depth_reset=bytes(C.c_float(float('-inf')))*n)
            rgba=native_buffers['rgba'];depth=native_buffers['depth'];picking=native_buffers['picking']
            def render_trial(mode,threads):
                if simd_set is not None and simd_set(mode)!=0:return None
                C.memmove(rgba,background,n*4)
                C.memmove(depth,native_buffers['depth_reset'],n*4)
                C.memset(picking,255,n*4)
                started=time.perf_counter()
                if cpu_draw(w,h,rgba,depth,picking,ts,len(ts),threads)!=0:return None
                return time.perf_counter()-started
            mode,threads=requested
            if simd_set is not None and (mode==0 or threads==0):
                key=(w,h,len(ts),mode,threads)
                if key not in tuning:
                    modes=[mode] if mode else [v for v in simd_modes.values() if v]
                    counts=[threads] if threads else [1,2,4,8]
                    tuning[key]={'queue':[(m,t) for _ in range(3) for m in modes for t in counts],'scores':{},'best':None}
                    if len(tuning)>16: tuning.pop(next(iter(tuning)))
                trial=tuning[key]
                if trial['queue']:
                    m,t=trial['queue'].pop(0)
                    elapsed=render_trial(m,t)
                    if elapsed is not None:
                        trial['scores'].setdefault((m,t),[]).append(elapsed)
                        trial['best']=min(trial['scores'],key=lambda k:statistics.median(trial['scores'][k]))
                        native_worker_count=t
                        return Image.frombytes('RGBA',(w,h),bytes(rgba)),(C.c_int32*n).from_buffer_copy(picking),native_worker_count,simd_get() if simd_get else 0
                if trial['best'] is not None:mode,threads=trial['best']
            if render_trial(mode,threads) is None:return None
            native_worker_count=threads
            return Image.frombytes('RGBA',(w,h),bytes(rgba)),(C.c_int32*n).from_buffer_copy(picking),native_worker_count,simd_get() if simd_get else 0
        return work
    import time
    import statistics
    fps_text=tk.StringVar(value='Render FPS: —')
    fps_overlay=tk.Label(canvas,textvariable=fps_text,anchor='w',bg='#20252b',fg='#ffffff',padx=6,pady=3)
    fps_overlay.place(x=8,y=8,anchor='nw')
    show_compass=tk.BooleanVar(value=True)
    compass=tk.Canvas(canvas,width=630,height=696,bg='#20252b',highlightthickness=0)
    compass_heading=[None]
    show_radar=tk.BooleanVar(value=True)
    radar=tk.Canvas(canvas,bg='#20252b',highlightthickness=0)
    radar_cache=[None]
    def update_radar(yaw,pitch,roll_degrees,px,py,pz):
        if not show_radar.get():
            radar.place_forget()
            radar_cache[0]=None
            return
        top=8+max(fps_overlay.winfo_height(),fps_overlay.winfo_reqheight())+12
        available=min(canvas.winfo_height()-top-8,canvas.winfo_width()//2-16)
        if available<100:
            radar.place_forget()
            radar_cache[0]=None
            return
        # Match the compass's 600-pixel circular face when space permits.
        size=min(882,available)
        key=(yaw,pitch,roll_degrees,px,py,pz,size,top)
        if radar_cache[0]==key:return
        radar_cache[0]=key
        radar.configure(width=size,height=size)
        radar.place(x=8,y=top,anchor='nw')
        radar.delete('all')
        cx,cy=size*.5,size*.44
        radius=size*.34
        font=('TkDefaultFont',-max(9,round(size*.047)),'bold')
        c,s=math.cos(yaw),math.sin(yaw)
        d,e=math.cos(pitch),math.sin(pitch)
        cr,sr=math.cos(math.radians(roll_degrees)),math.sin(math.radians(roll_degrees))
        def orient(x,y,z):
            x,z=x*c+z*s,-x*s+z*c
            y,z=y*d-z*e,y*e+z*d
            return x*cr-y*sr,x*sr+y*cr,z
        def point(x,y,z):
            a,b,_=orient(x,y,z)
            return cx+a*radius,cy-b*radius
        radar.create_oval(cx-radius,cy-radius,cx+radius,cy+radius,fill='#151b21',outline='#82909d')
        for fraction in (.33,.66):
            q=radius*fraction
            radar.create_oval(cx-q,cy-q,cx+q,cy+q,outline='#46535f')
        for plane in ((0,1),(0,2),(1,2)):
            coords=[]
            for i in range(73):
                a=i*math.tau/72
                v=[0.,0.,0.]
                v[plane[0]]=math.cos(a);v[plane[1]]=math.sin(a)
                coords.extend(point(*v))
            radar.create_line(*coords,fill='#46535f')
        ends=[]
        for axis,color in enumerate(('#ef5350','#66bb6a','#42a5f5')):
            for sign in (-1,1):
                v=[0.,0.,0.];v[axis]=sign
                a,b,z=orient(*v)
                ends.append((z,a,b,sign,axis,color))
        for z,a,b,sign,axis,color in sorted(ends):
            x,y=cx+a*radius,cy-b*radius
            radar.create_line(cx,cy,x,y,fill=color,width=max(1,round(size*.008)),dash=(4,3) if z<-.01 else ())
            if abs(a)+abs(b)<.12:
                # End-on axes share the origin; separate their labels.
                tx,ty=cx+(axis-1)*size*.12,cy+sign*size*.075
            else:
                tx,ty=cx+a*radius*1.18,cy-b*radius*1.18
            radar.create_text(tx,ty,text=('+' if sign>0 else '-')+'XYZ'[axis],fill=color,font=font)
        # X/Y are screen offsets; Z follows the same world-Z projection as draw().
        zx,zy=depth_pan(yaw,pitch,pz)
        mx,my=px+zx,py+zy
        norm=max(4096.,math.hypot(mx,my))
        mx,my=cx+mx/norm*radius,cy+my/norm*radius
        dot=max(2,size*.012)
        radar.create_oval(mx-dot,my-dot,mx+dot,my+dot,fill='white',outline='#151b21')
        for i,(name,value,color) in enumerate(zip('XYZ',(px,-py,pz),('#ef5350','#66bb6a','#42a5f5'))):
            radar.create_text(size*(i+.5)/3,size*.87,text=f'{name} {value:+.0f}',fill=color,font=font)
        radar.create_text(cx,size*.96,text='Viewport offsets',fill='#aab8c5',font=('TkDefaultFont',-max(8,round(size*.035))))
    axis_label_positions=[None]*6
    axis_labels=[tk.Label(canvas,text=sign+axis,fg=color,bg='#20252b',font=('TkDefaultFont',10,'bold'),padx=1,pady=0) for axis,color in zip('XYZ',('#ef5350','#66bb6a','#42a5f5')) for sign in ('-','+')]
    def update_compass(yaw,pitch,roll_degrees):
        if not show_compass.get():
            compass.place_forget()
            compass_heading[0]=None
            return
        heading=math.degrees(yaw)%360
        angles=(heading,math.degrees(pitch)%360,roll_degrees%360)
        if compass_heading[0]==angles:return
        compass_heading[0]=angles
        compass.place(relx=1,x=-8,y=8,anchor='ne')
        compass.delete('all')
        cx,cy=105,103
        compass.create_oval(5,3,205,203,fill='#10161c',outline='#82909d')
        # Orthographic hemisphere: classify each point on the visible unit
        # sphere by its dot product with the camera-space world-up vector.
        # Same pitch and roll transform as the model projection.
        radius=65
        r=math.radians(roll_degrees)
        upx=-math.cos(pitch)*math.sin(r)
        upy=math.cos(pitch)*math.cos(r)
        upz=math.sin(pitch)
        def sky(x,y):
            z=math.sqrt(max(0.,1-x*x-y*y))
            return upx*x+upy*y+upz*z>=0
        # Draw horizontal runs inside the circular instrument, not over the ring.
        for iy in range(-radius,radius+1):
            edge=int(math.sqrt(radius*radius-iy*iy))
            start=-edge
            last=sky(start/radius,-iy/radius)
            for ix in range(start+1,edge+2):
                current=sky(ix/radius,-iy/radius) if ix<=edge else not last
                if current!=last:
                    compass.create_line(cx+start,cy+iy,cx+ix,cy+iy,fill='#397da8' if last else '#926a43')
                    if ix<=edge:
                        compass.create_line(cx+ix,cy+iy,cx+ix+1,cy+iy,fill='#e1e7ec')
                    start=ix
                    last=current
        compass.create_oval(cx-radius,cy-radius,cx+radius,cy+radius,outline='#82909d',width=2)
        # Fixed reference and roll scale.
        for deg in range(0,360,15):
            a=math.radians(deg)
            sn,cs=math.sin(a),math.cos(a)
            compass.create_line(cx+sn*68,cy-cs*68,cx+sn*(75 if deg%30==0 else 71),cy-cs*(75 if deg%30==0 else 71),fill='#aab8c5')
        a=-r
        compass.create_line(cx+math.sin(a)*66,cy-math.cos(a)*66,cx+math.sin(a)*76,cy-math.cos(a)*76,fill='#ffd45a',width=3)
        compass.create_line(cx-32,cy,cx-10,cy,cx-10,cy+5,fill='#ffd45a',width=2)
        compass.create_line(cx+32,cy,cx+10,cy,cx+10,cy+5,fill='#ffd45a',width=2)
        compass.create_oval(cx-2,cy-2,cx+2,cy+2,fill='#ffd45a',outline='')
        names=('N','NNE','NE','ENE','E','ESE','SE','SSE','S','SSW','SW','WSW','W','WNW','NW','NNW')
        for i,name in enumerate(names):
            a=math.radians(i*22.5-heading)
            sn,cs=math.sin(a),math.cos(a)
            compass.create_line(cx+sn*97,cy-cs*97,cx+sn*93,cy-cs*93,fill='#aab8c5')
            compass.create_text(cx+sn*84,cy-cs*84,text=name,fill='#ff6868' if i==0 else '#e1e7ec',font=('TkDefaultFont',10 if i%2==0 else 8))
        compass.create_polygon(100,1,110,1,105,9,fill='white')
        compass.create_text(cx,211,text=f'Y {round(heading)%360:03d}° {names[int((heading+11.25)//22.5)%16]}',fill='white',font=('TkDefaultFont',10,'bold'),tags='readout')
        compass.create_text(cx,225,text=f'P {round(angles[1])%360:03d}°   R {round(angles[2])%360:03d}°',fill='#e1e7ec',font=('TkDefaultFont',10,'bold'),tags='readout')
        # Scale coordinates independently of fonts. Negative Tk font sizes
        # are physical pixels, avoiding Windows DPI multiplication.
        compass.scale('all',0,0,3,3)
        for item in compass.find_all():
            if compass.type(item)=='text':
                label=compass.itemcget(item,'text')
                readout='readout' in compass.gettags(item)
                size=30 if readout else (33 if len(label)==1 else 24 if len(label)==2 else 20)
                compass.itemconfigure(item,font=('TkDefaultFont',-size,'bold'))
            elif compass.type(item) in ('line','oval'):
                width=float(compass.itemcget(item,'width'))
                compass.itemconfigure(item,width=max(3,round(width*3)))
    def toggle_compass():
        compass_heading[0]=None
        draw()

    fps_stats={}
    benchmark=None
    benchmark_results=[]
    benchmark_label=tk.StringVar(value='Benchmark')
    def fps_config():
        return (backend.get(),bool(textured.get()),bool(wire.get()),quality.get(),canvas.winfo_width(),canvas.winfo_height())
    def record_fps(elapsed,config):
        key=(active_backend,)+config
        n,total,lo,hi=fps_stats.get(key,(0,0.,float('inf'),0.))
        now=time.perf_counter()
        if continuous_render.get() and benchmark is None and last_completion[0] is not None and last_completion[0][0]==key:
            elapsed=max(now-last_completion[0][1],1e-9)
        last_completion[0]=(key,now) if continuous_render.get() and benchmark is None else None
        fps=1/max(elapsed,1e-9)
        n+=1;total+=elapsed;lo=min(lo,fps);hi=max(hi,fps)
        fps_stats[key]=(n,total,lo,hi)
        requested,tex,edges,q,w,h=config
        fps_text.set(f'{active_backend} | Requested: {requested}\nFPS {fps:.1f} | Lowest {lo:.1f} | Average {n/total:.1f} | Highest {hi:.1f}\nTextures: {"On" if tex else "Off"} | Wireframe: {"On" if edges else "Off"} | {q} | View {w}x{h} | Frames {n}')
        if requested=='Vulkan GPU' and not edges and not active_backend.startswith('Vulkan GPU'):
            fps_text.set(fps_text.get()+'\nVulkan fallback: '+gpu_error[:350])
        benchmark_sample(elapsed,config)
        fps_overlay.configure(justify='left',fg='#65e695' if active_backend.startswith('Vulkan') else '#8bcaff' if active_backend.startswith('Native') else '#ffc080')
    def benchmark_sample(elapsed,config):
        if benchmark is None or not benchmark.get('awaiting'):return
        benchmark['awaiting']=False
        if config!=benchmark['config']:
            benchmark['cancel']=True
        if benchmark['frame']>=4:
            benchmark['samples'].append((active_backend,elapsed))
        benchmark['frame']+=1
        canvas.after_idle(benchmark_step)
    def benchmark_step():
        nonlocal benchmark
        if benchmark is None or renderer_closed:return
        if pending is not None:
            canvas.after(20,benchmark_step);return
        b=benchmark
        if b['cancel'] or b['index']>=len(b['cases']):
            for var,value in b['saved']:var.set(value)
            state[:]=b['camera']
            benchmark=None;benchmark_label.set('Benchmark')
            draw()
            if benchmark_results:
                path=filedialog.asksaveasfilename(parent=win,defaultextension='.csv',initialfile='wcw-render-benchmark.csv',filetypes=[('CSV report','*.csv')])
                if path:
                    import csv
                    with open(path,'w',newline='',encoding='utf-8') as f:
                        writer=csv.writer(f)
                        writer.writerow(('Requested','SIMD','Threads','Filter','Quality','Textures','Wireframe','Actual','Viewport','Frames','Lowest FPS','Average FPS','Highest FPS','Status'))
                        writer.writerows(benchmark_results)
            return
        case=b['cases'][b['index']]
        requested,mode,threads,filtering,q,tex,edges=case
        if b['frame']==0:
            for var,value in zip((backend,simd,workers,gpu_filter,quality,textured,wire),case):var.set(value)
            b['config']=fps_config()
        if b['frame']>=28:
            groups={}
            for actual,elapsed in b['samples']:groups.setdefault(actual,[]).append(elapsed)
            for actual,values in groups.items():
                expected='Python' if edges or requested=='Python' else requested
                status='Wireframe canvas' if edges else 'OK' if requested=='Automatic' or actual.startswith(expected) else 'Fallback'
                benchmark_results.append((*case,actual,f"{b['config'][4]}x{b['config'][5]}",len(values),1/max(values),len(values)/sum(values),1/min(values),status))
            b['index']+=1;b['frame']=0;b['samples']=[]
            canvas.after_idle(benchmark_step);return
        benchmark_label.set(f"Stop {b['index']+1}/{len(b['cases'])} ({b['frame']}/28)")
        state[:]=b['camera'];state[0]=2*math.pi*((b['frame']-4)%24)/24
        b['awaiting']=True
        draw()
    def start_benchmark():
        nonlocal benchmark
        if benchmark is not None:
            benchmark['cancel']=True;return
        if pending is not None:
            messagebox.showinfo('Benchmark','Wait for the current frame to finish.',parent=win);return
        if not messagebox.askyesno('Full benchmark','Test all available renderers, CPU modes, thread counts, quality levels and texture/wireframe combinations? This may take a long time. Do not move or resize the viewer during testing. Click Stop to cancel.',parent=win):return
        configs=[('Python','Automatic','Auto','Nearest'),('Automatic','Automatic','Auto','Nearest')]
        if gpu_exe is not None:configs.extend(('Vulkan GPU','Automatic','Auto',f) for f in ('Nearest','Bilinear'))
        if cpu_draw is not None:configs.extend(('Native CPU',m,t,'Nearest') for m in simd_modes for t in ('1','2','4','8','Auto'))
        cases=[(*c,q,tex,edges) for c in configs for q in ('Performance','Balanced','High','Native') for tex in (True,False) for edges in (False,True)]
        benchmark_results.clear()
        benchmark={'cases':cases,'index':0,'frame':0,'samples':[],'cancel':False,'awaiting':False,'camera':state[:],'saved':[(v,v.get()) for v in (backend,simd,workers,gpu_filter,quality,textured,wire)]}
        benchmark_step()
    def vulkan_diagnostics():
        nonlocal gpu_failed,gpu_error
        if pending is not None:
            messagebox.showinfo('Vulkan','Wait for current frame.',parent=win);return
        import subprocess
        report=['Vulkan diagnostics',f'Application: {sys.executable}',f'Renderer: {gpu_exe}',f'Last error: {gpu_error}',f'Actual renderer: {active_backend}',f'Requested renderer: {backend.get()}',f'Completed Vulkan frames: {gpu_completed}',f'Force Vulkan: {force_gpu.get()}',f'Vulkan transport: {gpu_transport.get()}',f'VSync requested: {gpu_vsync.get()}',f'Direct frames in flight requested: {gpu_frames.get()}',f'FPS cap: {fps_limit.get()}',f'Vulkan DLL: {gpu_dll}',f'DLL startup error: {gpu_dll_error or "None"}']
        if gpu_profile_samples:
            report.append(f'Vulkan profile (last {len(gpu_profile_samples)} frames; milliseconds):')
            for key in sorted(gpu_profile):
                vals=[p[key] for p in gpu_profile_samples if key in p]
                if vals:report.append(f'{key}: last={gpu_profile[key]:.3f}, min={min(vals):.3f}, mean={sum(vals)/len(vals):.3f}, max={max(vals):.3f}')
        if gpu_exe is not None:
            for name in ('vulkan-1.dll','shaders/mesh.vert.spv','shaders/mesh.frag.spv','WCWVulkanProbe.exe'):
                report.append(f'{name}: {(gpu_exe.parent/name).is_file()}')
            probe=gpu_exe.parent/'WCWVulkanProbe.exe'
            if probe.is_file():
                try:
                    p=subprocess.run([str(probe)],cwd=str(probe.parent),capture_output=True,text=True,errors='replace',timeout=15,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
                    report.extend([f'Probe exit: {p.returncode}',p.stdout,p.stderr])
                except Exception as exc:report.append(str(exc))
        messagebox.showinfo('Vulkan diagnostics','\n'.join(report),parent=win)
        path=filedialog.asksaveasfilename(parent=win,initialfile='wcw-vulkan-diagnostics.txt',defaultextension='.txt')
        if path:Path(path).write_text('\n'.join(report),encoding='utf-8')
    def retry_vulkan():
        nonlocal gpu_failed,gpu_error
        if pending is not None:return
        gpu_failed=False;gpu_error='Retrying';backend.set('Vulkan GPU');wire.set(False);draw()
    def show_fps_stats():
        dlg=compact_dialog(win);dlg.title('Renderer FPS statistics')
        cols=('Actual renderer','Requested','Textures','Wireframe','Quality','Viewport','Frames','Lowest','Average','Highest')
        tree=ttk.Treeview(dlg,columns=cols,show='headings',height=min(16,max(4,len(fps_stats))))
        for c in cols:
            tree.heading(c,text=c);tree.column(c,width=180 if c=='Actual renderer' else 105 if c in ('Requested','Viewport') else 75,stretch=False)
        tree.pack(fill='both',expand=True)
        for (actual,requested,tex,edges,q,w,h),(n,total,lo,hi) in fps_stats.items():
            tree.insert('', 'end',values=(actual,requested,'On' if tex else 'Off','On' if edges else 'Off',q,f'{w}x{h}',n,f'{lo:.1f}',f'{n/total:.1f}',f'{hi:.1f}'))
        bar=ttk.Scrollbar(dlg,orient='horizontal',command=tree.xview);bar.pack(fill='x');tree.configure(xscrollcommand=bar.set)
        def reset():
            fps_stats.clear();fps_text.set('FPS statistics reset');dlg.destroy();draw()
        tk.Button(dlg,text='Reset statistics',command=reset).pack()
    timings={'raster':0.,'present':0.}
    import concurrent.futures
    executor=concurrent.futures.ThreadPoolExecutor(max_workers=1,thread_name_prefix='wcw-render')
    pending=None
    redraw_pending=False
    native_failed=False
    renderer_closed=False
    poll_id=None
    def close_renderer(event):
        nonlocal renderer_closed,poll_id
        if event.widget is not canvas:return
        renderer_closed=True
        if continuous_job[0] is not None:
            try:canvas.after_cancel(continuous_job[0])
            except tk.TclError:pass
            continuous_job[0]=None
        if poll_id is not None:
            try:canvas.after_cancel(poll_id)
            except tk.TclError:pass
            poll_id=None
        executor.submit(close_gpu)
        executor.shutdown(wait=False)
    canvas.bind('<Destroy>',close_renderer,add='+')
    def continuous_tick():
        continuous_job[0]=None
        if renderer_closed or not continuous_render.get():return
        if benchmark is None and win.winfo_viewable() and canvas.winfo_viewable() and pending is None:
            draw()
        elif benchmark is not None or not win.winfo_viewable() or not canvas.winfo_viewable():
            last_completion[0]=None
        if not renderer_closed:continuous_job[0]=canvas.after(2,continuous_tick)
    def toggle_continuous():
        last_completion[0]=None
        if continuous_job[0] is not None:
            canvas.after_cancel(continuous_job[0]);continuous_job[0]=None
        if continuous_render.get():continuous_tick()
    def draw(*args):
        nonlocal redraw_pending
        if renderer_closed:return
        if pending is not None:
            redraw_pending=True
            return
        now=time.perf_counter()
        cap=fps_limit.get()
        delay=0 if cap=='Unlimited' else 1/int(cap)-(now-last_draw_start[0])
        if delay>0:
            if cap_job[0] is None:
                def capped_draw():
                    cap_job[0]=None
                    draw()
                cap_job[0]=canvas.after(max(1,math.ceil(delay*1000)),capped_draw)
            return
        if cap_job[0] is not None:
            canvas.after_cancel(cap_job[0]);cap_job[0]=None
        last_draw_start[0]=now
        timings.update(raster=0.,present=0.)
        started=time.perf_counter()
        config=fps_config()
        draw_frame(*args)
        if pending is None and not renderer_closed:record_fps(max(time.perf_counter()-started,1e-9),config)
    def draw_frame(*args):
        nonlocal photo, rendered, pixel_faces, display_size, active_backend, pending, redraw_pending, native_failed, poll_id, gpu_failed
        active_backend='Python'
        raster_start=time.perf_counter()
        config=fps_config()
        direct_requested=backend.get()=='Vulkan GPU' and gpu_transport.get()=='Direct (experimental)' and not gpu_failed
        if not direct_requested and gpu_state.get('session') is not None and getattr(gpu_state['session'],'direct',False):
            executor.submit(close_gpu).result()
        if wire.get() and not direct_requested:
            rendered=None;pixel_faces=[]
            canvas.delete('all')
        yaw,pitch,zoom,px,py,pz=state
        # HUD errors must not interrupt camera rendering.
        try:
            update_compass(yaw,pitch,roll.get())
            update_radar(yaw,pitch,roll.get(),px,py,pz)
        except (tk.TclError, ValueError, TypeError, NameError):
            radar_cache[0]=None
            radar.place_forget()
        c,s=math.cos(yaw),math.sin(yaw);d,e=math.cos(pitch),math.sin(pitch)
        dw,dh=max(1,canvas.winfo_width()),max(1,canvas.winfo_height())
        display_size=(dw,dh)
        limit={'Performance':320,'Balanced':480,'High':720,'Native':max(dw,dh)}[quality.get()]
        ratio=1 if wire.get() else min(1,limit/max(dw,dh))
        w,h=max(1,round(dw*ratio)),max(1,round(dh*ratio))
        scale=min(w,h)*.85*zoom
        zx,zy=depth_pan(yaw,pitch,pz)
        cx=w/2+(px+zx)*ratio;cy=h/2+(py+zy)*ratio
        cr,sr=math.cos(math.radians(roll.get())),math.sin(math.radians(roll.get()))
        def project(x,y,z):
            x,z=x*c+z*s,-x*s+z*c
            y,z=y*d-z*e,y*e+z*d
            x,y=x*cr-y*sr,x*sr+y*cr
            return cx+x*scale,cy-y*scale,z
        flip_y=flip.get()
        points=None
        def projected_points():
            nonlocal points
            if points is None:points=[project(x,-y if flip_y else y,z) for x,y,z in vertices]
            return points
        def guides(line,label):
            floor=min(-v[1] if flip_y else v[1] for v in vertices)
            def segment(a,b,color,width=1):
                line(project(*a)[:2],project(*b)[:2],color,width)
            if show_grid.get():
                for i in range(-10,11):
                    q=i/10
                    segment((q,floor,-1),(q,floor,1),"#48525c" if i%5==0 else "#343d46")
                    segment((-1,floor,q),(1,floor,q),"#48525c" if i%5==0 else "#343d46")
            if show_axes.get():
                for axis,color in enumerate(("#ef5350","#66bb6a","#42a5f5")):
                    for sign in (-1,1):
                        a=[0.,floor,0.]; b=a.copy(); b[axis]+=sign*.65
                        segment(a,b,color,8)
                        label(project(*b)[:2],("+" if sign>0 else "-")+"XYZ"[axis],color)

        positions=[None]*6
        if direct_requested and show_axes.get():
            floor=min(-v[1] if flip_y else v[1] for v in vertices)
            for axis in range(3):
                for j,sign in enumerate((-1,1)):
                    b=[0.,floor,0.];b[axis]+=sign*.65
                    x,y,_=project(*b)
                    x,y=round(x*dw/w),round(y*dh/h)
                    if 0<=x<dw and 0<=y<dh:
                        positions[axis*2+j]=(x,y)
        for i,(widget,pos) in enumerate(zip(axis_labels,positions)):
            if pos==axis_label_positions[i]:continue
            if pos is None:widget.place_forget()
            else:widget.place(x=pos[0],y=pos[1],anchor='center')
            axis_label_positions[i]=pos
        if not wire.get() or direct_requested:
            from PIL import ImageDraw
            image=None if direct_requested else Image.new("RGBA",(w,h),"#20252b")
            if image is not None:
                guide_draw=ImageDraw.Draw(image)
                guides(lambda a,b,c,w:guide_draw.line((a,b),fill=c,width=w),lambda p,t,c:guide_draw.text(p,t,fill=c))
            native=gpu_frame(w,h,ratio,image)
            preparation_ms=(time.perf_counter()-raster_start)*1000
            using_gpu=native is not None
            if native is None and backend.get()=='Vulkan GPU' and force_gpu.get():
                active_backend='Vulkan unavailable';canvas.delete('all');return
            if native is None and direct_requested and wire.get():
                gpu_failed=True
                canvas.after_idle(draw)
                return
            if native is None and image is None:
                image=Image.new('RGBA',(w,h),'#20252b')
                guide_draw=ImageDraw.Draw(image)
                guides(lambda a,b,c,w:guide_draw.line((a,b),fill=c,width=w),lambda p,t,c:guide_draw.text(p,t,fill=c))
            if native is None and not native_failed:native=native_frame(image,projected_points(),w,h)
            if native is not None:
                target=display_size
                pending=executor.submit(native)
                def poll():
                    nonlocal pending, redraw_pending, native_failed, photo, rendered, pixel_faces, active_backend, display_size, poll_id, gpu_failed, gpu_error, gpu_completed
                    poll_id=None
                    if renderer_closed:return
                    if not pending.done():
                        poll_id=canvas.after(8,poll)
                        return
                    try: result=pending.result()
                    except Exception as exc:
                        if using_gpu:gpu_error=str(exc)
                        result=None
                    pending=None
                    if result is None:
                        if using_gpu:gpu_failed=True
                        else:native_failed=True
                        redraw_pending=False
                        draw()
                        return
                    image,pixel_faces,count,mode=result
                    active_backend=('Vulkan GPU | '+mode) if using_gpu else ('Native CPU '+str(count or 'Auto')+' | '+{1:'Scalar',2:'SSE',4:'AVX2'}.get(mode,'Legacy DLL'))
                    if using_gpu:
                        gpu_completed+=1;gpu_error='None — Vulkan frame completed successfully'
                    display_size=target
                    rendered=image
                    present_start=time.perf_counter()
                    if image is not None:
                        photo=ImageTk.PhotoImage(image.resize(target,Image.Resampling.BILINEAR) if image.size!=target else image)
                        canvas.delete("all")
                        canvas.create_image(0,0,anchor='nw',image=photo)
                    elapsed=max(time.perf_counter()-raster_start,1e-9)
                    if using_gpu:
                        gpu_profile.clear();gpu_profile.update(gpu_state.get('profile',{}))
                        gpu_profile.update(preparation_ms=preparation_ms,presentation_ms=(time.perf_counter()-present_start)*1000,total_ms=elapsed*1000)
                        gpu_profile_samples.append(dict(gpu_profile))
                        if len(gpu_profile_samples)>240:del gpu_profile_samples[0]
                    record_fps(elapsed,config)
                    if using_gpu:
                        fps_text.set(fps_text.get()+'\n'+ ' | '.join(f'{k}: {gpu_profile[k]:.1f} ms' for k in ('queue_ms','pipe_read_ms','presentation_ms') if k in gpu_profile))
                    if redraw_pending:
                        redraw_pending=False
                        canvas.after_idle(draw)
                poll_id=canvas.after(8,poll)
                return
            rendered=None;pixel_faces=[]
            canvas.delete("all")
            points=projected_points()
            depth=[float("-inf")]*(w*h)
            pixel_faces=[-1]*(w*h)
            pix=image.load()
            repeat_uv=wrap_uv.get();selected_material=palette.get();isolated=isolate.get();use_textures=textured.get()
            for fi,(face,(ti,mat)) in enumerate(zip(faces,face_uv)):
                if isolated and selected_material!="Original materials" and mat!=selected_material:continue
                tex=active_texture(mat,fi) if use_textures else None
                rgba,rotation,mirror_u,mirror_v,brightness=overrides.get(mat,((255,255,255,255),0,False,False,100))
                corner_colors=polygon_colors.get(fi)
                light=group_lighting.get(face_groups[fi],(100,100,100,100))
                angle=math.radians(rotation); rc,rs=math.cos(angle),math.sin(angle)
                identity_color=rgba==(255,255,255,255) and brightness==100
                if not identity_color:
                    color_luts=[tuple(min(255,round(n*rgba[k]/255*brightness/100)) for n in range(256)) for k in range(3)]
                    alpha_lut=tuple(round(n*rgba[3]/255) for n in range(256))
                for j in range(1,len(face)-1):
                    corners=(0,j,j+1)
                    a,b,c=[points[face[k]] for k in corners]
                    den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
                    if abs(den)<1e-8:continue
                    valid=tex is not None and (fi in polygon_uv or all(0<=ti[k]<len(uv) for k in corners))
                    if valid:
                        ta,tb,tc=[polygon_uv[fi][k] if fi in polygon_uv else uv[ti[k]] for k in corners]
                        tw,th=tex.size;tp=tex.load()
                    x0=max(0,math.floor(min(a[0],b[0],c[0])));x1=min(w,math.ceil(max(a[0],b[0],c[0]))+1)
                    y0=max(0,math.floor(min(a[1],b[1],c[1])));y1=min(h,math.ceil(max(a[1],b[1],c[1]))+1)
                    ux,uy=b[1]-c[1],c[0]-b[0]
                    vx,vy=c[1]-a[1],a[0]-c[0]
                    for y in range(y0,y1):
                        ur=uy*(y+.5-c[1]);vr=vy*(y+.5-c[1])
                        for x in range(x0,x1):
                            dx=x+.5-c[0]
                            u=(ux*dx+ur)/den
                            v=(vx*dx+vr)/den
                            t=1-u-v
                            if min(u,v,t)<-1e-8:continue
                            z=u*a[2]+v*b[2]+t*c[2];idx=y*w+x
                            if z<=depth[idx]:continue
                            color=(133,151,168,255)
                            if valid:
                                su=u*ta[0]+v*tb[0]+t*tc[0]; sv=1-u*ta[1]-v*tb[1]-t*tc[1]
                                if mirror_u:su=1-su
                                if mirror_v:sv=1-sv
                                su,sv=.5+(su-.5)*rc-(sv-.5)*rs,.5+(su-.5)*rs+(sv-.5)*rc
                                tx=math.floor(su*tw)%tw if repeat_uv else max(0,min(tw-1,math.floor(su*tw)))
                                ty=math.floor(sv*th)%th if repeat_uv else max(0,min(th-1,math.floor(sv*th)))
                                raw=tp[tx,ty]
                                color=raw if identity_color else (color_luts[0][raw[0]],color_luts[1][raw[1]],color_luts[2][raw[2]],alpha_lut[raw[3]])
                            if corner_colors:
                                modulation=[sum(weight*corner_colors[k][ch] for weight,k in zip((u,v,t),corners)) for ch in range(4)]
                                color=tuple(min(255,round(color[k]*modulation[k]/128)) for k in range(3))+(round(color[3]*modulation[3]/255),)
                            if light!=(100,100,100,100):
                                color=tuple(min(255,round(color[k]*light[k]*light[3]/10000)) for k in range(3))+(color[3],)
                            if color[3]==0:continue
                            if color[3]<255:
                                dst=pix[x,y]; opacity=color[3]/255
                                color=tuple(round(color[k]*opacity+dst[k]*(1-opacity)) for k in range(3))+(255,)
                            pix[x,y]=color;depth[idx]=z;pixel_faces[idx]=fi
            timings['raster']=time.perf_counter()-raster_start
            present_start=time.perf_counter()
            rendered=image
            photo=ImageTk.PhotoImage(image.resize(display_size,Image.Resampling.BILINEAR) if image.size!=display_size else image)
            canvas.create_image(0,0,anchor="nw",image=photo)
            timings['present']=time.perf_counter()-present_start
            return
        points=projected_points()
        guides(lambda a,b,c,w:canvas.create_line(*a,*b,fill=c,width=w),lambda p,t,c:canvas.create_text(*p,text=t,fill=c))
        for face in sorted(faces,key=lambda f:sum(points[i][2] for i in f)/len(f)):
            coords=[q for i in face for q in points[i][:2]]
            canvas.create_polygon(*coords,fill="" if wire.get() else "#8597a8",outline="#354653" if not wire.get() else "#b6c6d4")
    def native_material(fi=None):
        mat=palette.get() if fi is None else face_uv[fi][1]
        bindings=native_bindings if fi is None else polygon_bindings
        pages=native_pages if fi is None else polygon_pages
        key=mat if fi is None else fi
        if fi is None and mat=='Original materials':
            messagebox.showinfo('Native material','Select a named material first.',parent=win);return
        dlg=compact_dialog(win);dlg.title('Native VRAM material: '+str(mat) if fi is None else f'Native VRAM polygon {fi}')
        status=tk.StringVar(value='Upload TIM files in game order; UVs must be normalized to a full page.')
        tk.Label(dlg,textvariable=status,wraplength=550).pack()
        tp,cl,window=bindings.get(key,native_bindings.get(mat,(0,0,(0,0,0,0))))
        values=[]
        for name,value in zip(('TPAGE','CLUT','Mask X','Mask Y','Offset X','Offset Y'),(tp,cl,*window)):
            tk.Label(dlg,text=name).pack()
            v=tk.StringVar(value=hex(value));values.append(v);tk.Entry(dlg,textvariable=v).pack()
        def upload():
            paths=filedialog.askopenfilenames(parent=dlg,filetypes=[('TIM textures','*.tim'),('All files','*.*')])
            try:
                for p in paths:native_vram.load_tim(Path(p).read_bytes())
                rebuild_native();draw();status.set(f'{len(native_vram.uploads)} VRAM rectangles loaded')
            except Exception as e:status.set(str(e))
        def apply():
            try:
                t,c,*w=[int(v.get(),0) for v in values]
                if not 0<=t<=65535 or not 0<=c<=32767:raise ValueError('Invalid TPAGE or CLUT')
                if not native_vram.uploads:raise ValueError('Upload native textures first')
                page=native_vram.page(t,c,tuple(w))
                bindings[key]=(t,c,tuple(w));pages[key]=page
                use_native.set(True);textured.set(True);draw();status.set('Native page assigned to '+str(key))
            except Exception as e:status.set(str(e))
        def restore():
            bindings.pop(key,None);pages.pop(key,None);draw();status.set('Original material restored')
        tk.Button(dlg,text='Upload TIM files',command=upload).pack()
        tk.Button(dlg,text='Apply native binding',command=apply).pack()
        tk.Button(dlg,text='Restore original material',command=restore).pack()
    def edit_material():
        mat=palette.get()
        if mat not in materials:
            messagebox.showinfo("Material controls","Select a named material first.",parent=win);return
        dlg=compact_dialog(win);dlg.title(f"Preview material: {mat}")
        rgba,rot,mu,mv,bright=overrides.get(mat,((255,255,255,255),0,False,False,100))
        values=[tk.IntVar(value=v) for v in (*rgba,rot,bright)]
        flips=[tk.BooleanVar(value=v) for v in (mu,mv)]
        def apply():
            overrides[mat]=(tuple(v.get() for v in values[:4]),values[4].get(),flips[0].get(),flips[1].get(),values[5].get());draw()
        for label,var,limit in zip(("Red","Green","Blue","Alpha","UV rotation","Brightness %"),values,(255,255,255,255,360,200)):
            tk.Scale(dlg,label=label,variable=var,from_=0,to=limit,orient="horizontal",length=320).pack(fill="x")
        for label,var in zip(("Mirror U","Mirror V"),flips):scaled_checkbox(dlg,text=label,variable=var).pack(anchor="w")
        tk.Button(dlg,text="Apply to preview",command=apply).pack()
        def restore():
            overrides.pop(mat,None)
            for var,v in zip(values,(255,255,255,255,0,100)):var.set(v)
            for var in flips:var.set(False)
            draw()
        tk.Button(dlg,text="Restore original",command=restore).pack()
        tk.Label(dlg,text="Preview only; not native PS1 lighting or save data.").pack(padx=8,pady=8)
    def appearance_metadata(load=False):
        import json,hashlib,base64,struct
        try:
            digest=hashlib.sha256(Path(path).read_bytes()).hexdigest()
            if not load:
                target=filedialog.asksaveasfilename(parent=win,defaultextension='.json',initialfile=Path(path).stem+'.appearance.json')
                if not target:return
                assets={str(q.relative_to(folder)):hashlib.sha256(q.read_bytes()).hexdigest() for q in [*material_paths.values(),*[local(n) for n in libraries]]}
                doc={'version':1,'model_sha256':digest,'assets':assets,'material_overrides':overrides,'group_lighting':group_lighting,'native_bindings':native_bindings,'polygon_bindings':polygon_bindings,'polygon_uv':polygon_uv,'polygon_colors':polygon_colors,'native_enabled':use_native.get(),'vram_le16':base64.b64encode(struct.pack('<524288H',*native_vram.words)).decode('ascii') if native_vram.uploads else None}
                Path(target).write_text(json.dumps(doc,indent=2),encoding='utf-8')
                return
            target=filedialog.askopenfilename(parent=win,filetypes=[('Appearance metadata','*.json')])
            if not target:return
            if Path(target).stat().st_size>16000000:raise ValueError('Metadata too large')
            doc=json.loads(Path(target).read_text(encoding='utf-8'))
            if doc['version']!=1 or doc['model_sha256']!=digest:raise ValueError('Metadata does not match this model')
            for name,h in doc['assets'].items():
                if hashlib.sha256(local(name).read_bytes()).hexdigest()!=h:raise ValueError('Asset checksum mismatch: '+name)
            def poly(name):
                result={int(k):v for k,v in doc[name].items()}
                if any(not 0<=k<len(faces) for k in result):raise ValueError('Invalid polygon index')
                return result
            def numbers(seq,n,lo,hi):
                if len(seq)!=n or any(type(v) not in (int,float) or not math.isfinite(v) or not lo<=v<=hi for v in seq):raise ValueError('Invalid metadata values')
                return tuple(seq)
            pu=poly('polygon_uv');pc=poly('polygon_colors')
            for k,v in pu.items():
                if len(v)!=len(faces[k]):raise ValueError('UV corner count mismatch')
                pu[k]=[numbers(q,2,-32,32) for q in v]
            for k,v in pc.items():
                if len(v)!=len(faces[k]):raise ValueError('Colour corner count mismatch')
                pc[k]=[numbers(q,4,0,255) for q in v]
            gl={k:numbers(v,4,0,200) for k,v in doc['group_lighting'].items()}
            if any(k not in face_groups for k in gl):raise ValueError('Unknown body group')
            mo={}
            names={m for _,m in face_uv if m is not None}
            for k,(rgba,rot,mu,mv,bright) in doc['material_overrides'].items():
                if k not in names or type(mu)!=bool or type(mv)!=bool:raise ValueError('Invalid material override')
                mo[k]=(numbers(rgba,4,0,255),numbers([rot],1,0,360)[0],mu,mv,numbers([bright],1,0,200)[0])
            nb=doc['native_bindings'];pb=poly('polygon_bindings')
            if any(k not in names for k in nb):raise ValueError('Unknown native material')
            for mapping in (nb,pb):
                for k,(tp,cl,w) in mapping.items():
                    if type(tp)!=int or type(cl)!=int or not 0<=tp<=65535 or not 0<=cl<=32767 or len(w)!=4 or any(type(v)!=int or not 0<=v<=31 for v in w):raise ValueError('Invalid native binding')
            candidate=PSXTextureVRAM()
            if doc['vram_le16']:
                raw=base64.b64decode(doc['vram_le16'],validate=True)
                if len(raw)!=1048576:raise ValueError('Invalid VRAM size')
                candidate.upload(0,0,1024,512,struct.unpack('<524288H',raw))
            elif nb or pb:raise ValueError('Native bindings require VRAM')
            np={k:candidate.page(*v) for k,v in nb.items()}
            pp={k:candidate.page(*v) for k,v in pb.items()}
            native_vram.words=candidate.words;native_vram.uploads=candidate.uploads
            for dest,src in ((overrides,mo),(group_lighting,gl),(native_bindings,nb),(polygon_bindings,pb),(polygon_uv,pu),(polygon_colors,pc),(native_pages,np),(polygon_pages,pp)):
                dest.clear();dest.update(src)
            use_native.set(bool(doc['native_enabled']));textured.set(True);draw()
        except Exception as e:messagebox.showerror('Appearance metadata',str(e),parent=win)
    def body_lighting(initial=None):
        dlg=compact_dialog(win);dlg.title('Body group lighting')
        groups=list(dict.fromkeys(face_groups))
        selected=tk.StringVar(value=initial if initial in groups else groups[0])
        combo=ttk.Combobox(dlg,textvariable=selected,values=groups,state='readonly');combo.pack()
        vals=[tk.IntVar(value=100) for _ in range(4)]
        def load(*args):
            for v,n in zip(vals,group_lighting.get(selected.get(),(100,100,100,100))):v.set(n)
        combo.bind('<<ComboboxSelected>>',load)
        for name,var in zip(('Red %','Green %','Blue %','Brightness %'),vals):
            tk.Scale(dlg,label=name,variable=var,from_=0,to=200,orient='horizontal',length=320).pack()
        def apply():
            group_lighting[selected.get()]=tuple(v.get() for v in vals);draw()
        def restore():
            group_lighting.pop(selected.get(),None);load();draw()
        tk.Button(dlg,text='Apply group lighting',command=apply).pack()
        tk.Button(dlg,text='Restore group',command=restore).pack()
        tk.Label(dlg,text='Uses OBJ group/object names, not verified native body-part IDs.').pack()
        load()
    def edit_polygon_color(fi):
        dlg=compact_dialog(win);dlg.title(f'Polygon {fi} colour modulation')
        tk.Label(dlg,text='PS1-style RGB modulation: 128 = neutral; alpha 255 = opaque. Preview only.').pack()
        fields=tk.Frame(dlg);fields.pack()
        for j,n in enumerate(('Corner','Red','Green','Blue','Alpha')):tk.Label(fields,text=n).grid(row=0,column=j)
        entries=[]
        for i,c in enumerate(polygon_colors.get(fi,[(128,128,128,255)]*len(faces[fi]))):
            tk.Label(fields,text=str(i)).grid(row=i+1,column=0)
            row=[]
            for j,v in enumerate(c):
                var=tk.StringVar(value=str(v));row.append(var)
                tk.Entry(fields,textvariable=var,width=7).grid(row=i+1,column=j+1)
            entries.append(row)
        status=tk.StringVar();tk.Label(dlg,textvariable=status).pack()
        def apply():
            try:
                colors=[tuple(int(v.get(),0) for v in row) for row in entries]
                if any(not 0<=v<=255 for c in colors for v in c):raise ValueError('Colour values must be 0..255')
                polygon_colors[fi]=colors;draw();status.set('Applied to selected polygon')
            except Exception as e:status.set(str(e))
        def uniform():
            for row in entries[1:]:
                for v,src in zip(row,entries[0]):v.set(src.get())
            apply()
        def restore():
            polygon_colors.pop(fi,None)
            for row in entries:
                for v,n in zip(row,(128,128,128,255)):v.set(str(n))
            draw();status.set('Original colour restored')
        for n,fn in [('Apply per-corner colours',apply),('Copy first corner to all',uniform),('Restore original',restore)]:
            tk.Button(dlg,text=n,command=fn).pack()
    def edit_polygon_uv(fi):
        ti,mat=face_uv[fi]
        coords=polygon_uv.get(fi,[uv[i] if 0<=i<len(uv) else (0.,0.) for i in ti])
        dlg=compact_dialog(win);dlg.title(f'Polygon {fi} UV coordinates')
        tk.Label(dlg,text='Full-page PS1 pixel coordinates; U right, V down. Preview only.').pack()
        fields=tk.Frame(dlg);fields.pack()
        for j,n in enumerate(('Corner','U pixel','V pixel','Normalized OBJ UV')):tk.Label(fields,text=n).grid(row=0,column=j)
        entries=[]
        for j,(u,v) in enumerate(coords):
            x=tk.StringVar(value=str(round(u*256,6)));y=tk.StringVar(value=str(round((1-v)*256,6)))
            tk.Label(fields,text=str(j)).grid(row=j+1,column=0)
            tk.Entry(fields,textvariable=x,width=12).grid(row=j+1,column=1)
            tk.Entry(fields,textvariable=y,width=12).grid(row=j+1,column=2)
            tk.Label(fields,text=f'{u:.6f}, {v:.6f}').grid(row=j+1,column=3)
            entries.append((x,y))
        status=tk.StringVar();tk.Label(dlg,textvariable=status).pack()
        def read():
            pts=[(float(x.get()),float(y.get())) for x,y in entries]
            if any(not math.isfinite(v) or not -4096<=v<=4096 for pt in pts for v in pt):raise ValueError('Invalid UV coordinate')
            return pts
        def apply():
            try:
                polygon_uv[fi]=[(x/256,1-y/256) for x,y in read()]
                draw();status.set('Polygon UV override applied')
            except Exception as e:status.set(str(e))
        def transform(kind):
            try:
                pts=read();cx=sum(x for x,y in pts)/len(pts);cy=sum(y for x,y in pts)/len(pts)
                for (a,b),(x,y) in zip(entries,pts):
                    if kind=='rotate':x,y=cx-(y-cy),cy+(x-cx)
                    elif kind=='mirror U':x=2*cx-x
                    elif kind=='mirror V':y=2*cy-y
                    a.set(str(round(x,6)));b.set(str(round(y,6)))
                apply()
            except Exception as e:status.set(str(e))
        def restore():
            polygon_uv.pop(fi,None)
            for (a,b),i in zip(entries,ti):
                u,v=uv[i] if 0<=i<len(uv) else (0.,0.)
                a.set(str(u*256));b.set(str((1-v)*256))
            draw();status.set('Original UV restored')
        for n,fn in [('Apply',apply),('Rotate 90 degrees',lambda:transform('rotate')),('Mirror U',lambda:transform('mirror U')),('Mirror V',lambda:transform('mirror V')),('Restore original',restore)]:
            tk.Button(dlg,text=n,command=fn).pack()
    pick_pending=False
    def inspect_pixel(event):
        nonlocal pick_pending
        if rendered is None:return
        w,h=rendered.size
        dw,dh=display_size
        if not (0<=event.x<dw and 0<=event.y<dh):return
        x,y=min(w-1,event.x*w//dw),min(h-1,event.y*h//dh)
        if len(pixel_faces)!=w*h:
            if not active_backend.startswith('Vulkan GPU') or pending is not None or pick_pending:
                info.set('Wait for the current render to finish');return
            session=gpu_state.get('session')
            matrix=gpu_state.get('pick_matrix')
            ids=gpu_state.get('face_ids',())
            if session is None or matrix is None:return
            pick_pending=True
            def pick():
                fw,fh,raw=session.render(matrix,picking=True)
                offset=4*(min(fh-1,y*fh//h)*fw+min(fw-1,x*fw//w))
                r,g,b=raw[offset:offset+3]
                index=r|(g<<8)|(b<<16)
                return ids[index-1] if 0<index<=len(ids) else -1
            future=executor.submit(pick)
            def finish():
                nonlocal pick_pending
                if renderer_closed:return
                if not future.done():canvas.after(8,finish);return
                pick_pending=False
                try:fi=future.result()
                except Exception as exc:info.set('GPU picking failed: '+str(exc));return
                inspect_face(fi)
            canvas.after(8,finish)
            return
        inspect_face(pixel_faces[y*w+x])
    def inspect_face(fi):
        if fi<0:info.set("Background");return
        ti,mat=face_uv[fi]
        coords=polygon_uv.get(fi,[uv[i] if 0<=i<len(uv) else None for i in ti])
        info.set(f"Polygon {fi} | material {mat} | UV {coords}")
        dlg=compact_dialog(win);dlg.title("Polygon texture and UV inspection")
        tk.Label(dlg,text=f"Polygon {fi} | Material: {mat}\nTexture: {material_paths.get(mat)}\nNative binding: {native_bindings.get(mat) if use_native.get() else None}\nVertex indices: {faces[fi]}",wraplength=720,justify="left").pack(padx=8,pady=8)
        tk.Button(dlg,text='Body group lighting',command=lambda:body_lighting(face_groups[fi])).pack()
        tk.Label(dlg,text='Body group: '+face_groups[fi]).pack()
        tk.Button(dlg,text='Edit polygon colour',command=lambda:edit_polygon_color(fi)).pack()
        tk.Button(dlg,text='Edit polygon UV',command=lambda:edit_polygon_uv(fi)).pack()
        tk.Button(dlg,text='Override this polygon only',command=lambda:native_material(fi)).pack()
        tk.Label(dlg,text=f'Polygon binding: {polygon_bindings.get(fi)}').pack()
        tex=active_texture(mat,fi)
        if tex is None:
            tk.Label(dlg,text="No diffuse texture assigned to this polygon").pack()
            return
        tw,th=tex.size
        factor=min(512/tw,512/th)
        dw,dh=max(1,round(tw*factor)),max(1,round(th*factor))
        preview=Image.new("RGBA",(dw,dh),"#cccccc")
        from PIL import ImageDraw
        checker=ImageDraw.Draw(preview)
        for yy in range(0,dh,12):
            for xx in range(0,dw,12):
                if (xx//12+yy//12)%2:checker.rectangle((xx,yy,min(xx+11,dw-1),min(yy+11,dh-1)),fill="#888888")
        preview.alpha_composite(tex.resize((dw,dh),Image.Resampling.NEAREST))
        overlay=tk.Canvas(dlg,width=dw,height=dh,highlightthickness=0)
        overlay.pack()
        overlay.photo=ImageTk.PhotoImage(preview)
        overlay.create_image(0,0,anchor="nw",image=overlay.photo)
        if all(p is not None for p in coords):
            xy=[(u*dw,(1-v)*dh) for u,v in coords]
            for j,(x,y) in enumerate(xy):
                nx,ny=xy[(j+1)%len(xy)]
                overlay.create_line(x,y,nx,ny,fill="#ffdf00",width=2)
                overlay.create_oval(x-3,y-3,x+3,y+3,fill="#ffdf00")
                overlay.create_text(x+8,y+8,text=str(j),fill="#ffdf00")
        tk.Label(dlg,text=f"Texture size: {tw} x {th} | UV outline (unwrapped) | Checkerboard shows transparency").pack(pady=4)
        report="\n".join(f"Corner {j}: UV {p}" + (f" | texel ({p[0]*tw:.2f}, {(1-p[1])*th:.2f})" if p is not None else "") for j,p in enumerate(coords))
        tk.Label(dlg,text=report,justify="left").pack(padx=8,pady=4)
        def copy_report():
            dlg.clipboard_clear()
            dlg.clipboard_append(f"Model: {path}\nPolygon: {fi}\nMaterial: {mat}\nTexture: {material_paths.get(mat)}\nSize: {tw} x {th}\nVertices: {faces[fi]}\n{report}")
        tk.Button(dlg,text="Copy diagnostic report",command=copy_report).pack(pady=8)

    def export_png():
        if rendered is None:
            messagebox.showinfo("Export PNG","Select solid or textured mode first.",parent=win);return
        p=filedialog.asksaveasfilename(parent=win,defaultextension=".png",filetypes=[("PNG image","*.png")],initialfile=Path(path).stem+"_preview.png")
        if p:
            try:rendered.save(p,format="PNG")
            except OSError as e:messagebox.showerror("Export PNG",str(e),parent=win)
    def depth_pan(yaw,pitch,pz):
        # Project a world-Z translation into the orthographic screen plane.
        r=math.radians(roll.get())
        x=pz*math.sin(yaw)
        y=-pz*math.cos(yaw)*math.sin(pitch)
        return x*math.cos(r)-y*math.sin(r),-(x*math.sin(r)+y*math.cos(r))
    def sync_camera():
        camera_vars[0].set(round(math.degrees(state[0])%360,1))
        camera_vars[1].set(round(math.degrees(state[1])%360,1))
        camera_vars[2].set(round(state[2],2))
        camera_vars[4].set(round(-state[4]))
        camera_vars[5].set(round(state[3]))
        camera_vars[6].set(round(state[5]))
    camera_job=[None]
    def queue_camera_draw():
        if camera_job[0] is not None:return
        def finish():
            camera_job[0]=None
            if canvas.winfo_exists():draw()
        camera_job[0]=canvas.after(35,finish)
    def camera_change(index,value):
        v=float(value)
        if index<2:state[index]=math.radians(v)
        elif index==2:state[2]=v
        elif index==4:state[4]=-v
        elif index==5:state[3]=v
        elif index==6:state[5]=v
        else:roll.set(v)
        queue_camera_draw()
    def camera_step(index,delta):
        v=camera_vars[index].get()+delta
        if index==2:
            v=round(v,2)
            if v>12:v=.15
            elif v<.15:v=12
        elif index>=4:v=max(-4096,min(4096,v))
        else:v=v%360
        camera_vars[index].set(v);camera_change(index,v)
    def cardinal(degrees):
        state[0]=math.radians(degrees);state[1]=0.;roll.set(0);sync_camera();draw()
    camera_bar=tk.Frame(win);camera_bar.pack(fill="x")
    for i,(name,low,high,step) in enumerate((("Yaw",0,360,1),("Pitch",0,360,1),("Zoom",.15,12,.05),("R / Roll",0,360,1),("Y position",-4096,4096,1),("X position",-4096,4096,1),("Z position",-4096,4096,1))):
        row=tk.Frame(camera_bar);row.pack(fill="x")
        tk.Label(row,text=name,width=10,anchor="w").pack(side="left")
        tk.Button(row,text="-",repeatdelay=350,repeatinterval=60,command=lambda i=i,step=step:camera_step(i,-step)).pack(side="left")
        tk.Scale(row,from_=low,to=high,resolution=step,orient="horizontal",variable=camera_vars[i],command=lambda v,i=i:camera_change(i,v)).pack(side="left",fill="x",expand=True)
        tk.Button(row,text="+",repeatdelay=350,repeatinterval=60,command=lambda i=i,step=step:camera_step(i,step)).pack(side="left")
    directions=tk.Frame(camera_bar);directions.pack()
    for i,name in enumerate(("N","NNE","NE","ENE","E","ESE","SE","SSE","S","SSW","SW","WSW","W","WNW","NW","NNW")):
        degrees=i*22.5
        tk.Button(directions,text=name,width=5,command=lambda d=degrees:cardinal(d)).grid(row=i//4,column=i%4,sticky="ew",padx=2,pady=1)
    guide_controls=tk.Frame(camera_bar);guide_controls.pack()
    scaled_checkbox(guide_controls,text="XYZ axes",variable=show_axes,command=draw).pack(side="left")
    scaled_checkbox(guide_controls,text="Grid",variable=show_grid,command=draw).pack(side="left")
    scaled_checkbox(guide_controls,text="Compass",variable=show_compass,command=toggle_compass).pack(side="left")
    scaled_checkbox(guide_controls,text="XYZ radar",variable=show_radar,command=draw).pack(side="left")
    def start(event):
        canvas.focus_set()
        last[:]=[event.x,event.y]
    def drag(event,pan=False):
        dx,dy=event.x-last[0],event.y-last[1];start(event)
        if pan:
            state[3]=max(-4096,min(4096,state[3]+dx));state[4]=max(-4096,min(4096,state[4]+dy));sync_camera()
        else:state[0]+=dx*.01;state[1]+=dy*.01;sync_camera()
        queue_camera_draw()
    def zoom(event):
        delta=getattr(event,'delta',0)
        if delta:
            state[2]=max(.15,min(12,state[2]*1.1**(delta/120.0)))
            sync_camera()
            queue_camera_draw()
        return "break"
    def window_wheel(event):
        x,y=canvas.winfo_pointerxy()
        if (canvas.winfo_rootx()<=x<canvas.winfo_rootx()+canvas.winfo_width()
                and canvas.winfo_rooty()<=y<canvas.winfo_rooty()+canvas.winfo_height()):
            return zoom(event)

    def reset():
        state[:]=[0.,0.,1.,0.,0.,0.];roll.set(0);sync_camera();draw()
    scaled_checkbox(controls,text="Textures",variable=textured,command=draw).pack(side="left")
    combo=ttk.Combobox(controls,textvariable=palette,state="readonly",values=["Original materials",*dict.fromkeys([*materials,*[m for _,m in face_uv if m is not None]])],width=20)
    combo.pack(side="left");combo.bind("<<ComboboxSelected>>",draw)
    diagnostics=tk.Frame(win);diagnostics.pack()
    scaled_checkbox(diagnostics,text="Isolate selected material",variable=isolate,command=draw).pack(side="left")
    tk.Button(diagnostics,text="Material controls",command=edit_material).pack(side="left")
    scaled_checkbox(diagnostics,text="Repeat UV (diagnostic)",variable=wrap_uv,command=draw).pack(side="left")
    nativebar=tk.Frame(win);nativebar.pack()
    tk.Button(nativebar,text="Save appearance",command=appearance_metadata).pack(side="left")
    tk.Button(nativebar,text="Load appearance",command=lambda:appearance_metadata(True)).pack(side="left")
    tk.Button(nativebar,text="Body lighting",command=body_lighting).pack(side="left")
    tk.Button(nativebar,text="Native VRAM material",command=native_material).pack(side="left")
    scaled_checkbox(nativebar,text="Use native bindings",variable=use_native,command=draw).pack(side="left")
    tk.Label(win,textvariable=info,wraplength=760).pack()
    scaled_checkbox(controls,text="Wireframe",variable=wire,command=draw).pack(side="left")
    scaled_checkbox(controls,text="Flip Y",variable=flip,command=draw).pack(side="left")
    tk.Button(controls,text="Reset camera",command=reset).pack(side="left")
    tk.Button(controls,text="Export PNG",command=export_png).pack(side="left")
    graphics_dialog=[None]
    def graphics_options():
        if graphics_dialog[0] is not None and graphics_dialog[0].winfo_exists():
            graphics_dialog[0].lift();return
        panel=tk.Toplevel(win);graphics_dialog[0]=panel
        panel.title('Graphics Options');panel.transient(win);panel.resizable(False,False)
        panel.columnconfigure(1,weight=1)
        tk.Label(panel,text="Rendering quality",anchor='w').grid(row=0,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,quality,'Performance','Balanced','High','Native',command=draw).grid(row=0,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="Renderer",anchor='w').grid(row=1,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,backend,'Automatic','Vulkan GPU','Native CPU','Python',command=draw).grid(row=1,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="GPU filtering",anchor='w').grid(row=2,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,gpu_filter,'Nearest','Bilinear',command=draw).grid(row=2,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="CPU workers",anchor='w').grid(row=3,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,workers,'Auto','1','2','4','8',command=draw).grid(row=3,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="CPU SIMD",anchor='w').grid(row=4,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,simd,*simd_modes,command=draw).grid(row=4,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="FPS statistics",anchor='w').grid(row=5,column=0,sticky='w',padx=8,pady=3)
        tk.Button(panel,text='FPS statistics',command=show_fps_stats).grid(row=5,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="Test Vulkan",anchor='w').grid(row=6,column=0,sticky='w',padx=8,pady=3)
        tk.Button(panel,text='Test Vulkan',command=vulkan_diagnostics).grid(row=6,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="Retry Vulkan",anchor='w').grid(row=7,column=0,sticky='w',padx=8,pady=3)
        tk.Button(panel,text='Retry Vulkan',command=retry_vulkan).grid(row=7,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="Vulkan transport",anchor='w').grid(row=8,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,gpu_transport,'DLL preferred','DLL only','EXE only','Direct (experimental)',command=lambda _:retry_vulkan()).grid(row=8,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="Vertical synchronisation",anchor='w').grid(row=9,column=0,sticky='w',padx=8,pady=3)
        scaled_checkbox(panel,text='VSync',variable=gpu_vsync,command=lambda:retry_vulkan()).grid(row=9,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="FPS limit",anchor='w').grid(row=10,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,fps_limit,'Unlimited','30','60','75','90','120','144','165','240','360',command=draw).grid(row=10,column=1,sticky='ew',padx=8,pady=3)
        tk.Label(panel,text="Force Vulkan",anchor='w').grid(row=11,column=0,sticky='w',padx=8,pady=3)
        scaled_checkbox(panel,text='Force Vulkan',variable=force_gpu,command=draw).grid(row=11,column=1,sticky='ew',padx=8,pady=3)
        scaled_checkbox(panel,text='Continuous rendering',variable=continuous_render,command=toggle_continuous).grid(row=12,column=0,columnspan=2,sticky='w',padx=8,pady=3)
        tk.Label(panel,text='Direct frames in flight',anchor='w').grid(row=13,column=0,sticky='w',padx=8,pady=3)
        tk.OptionMenu(panel,gpu_frames,'1','2','3',command=lambda _:retry_vulkan()).grid(row=13,column=1,sticky='ew',padx=8,pady=3)
        tk.Button(panel,text='Close',command=panel.destroy).grid(row=14,column=0,columnspan=2,pady=8)
    tk.Button(controls,textvariable=benchmark_label,command=start_benchmark).pack(side='left')
    tk.Button(controls,text='Graphics Options',command=graphics_options).pack(side='left')
    resize_job=[None]
    def redraw_after_resize(event=None):
        if resize_job[0] is not None:canvas.after_cancel(resize_job[0])
        def finish():
            resize_job[0]=None
            if canvas.winfo_exists():draw()
        resize_job[0]=canvas.after(120,finish)
    def hot_toggle(var,action=draw):
        var.set(not var.get());action();return "break"
    for key,var,action in (("F2",wire,draw),("F3",flip,draw),("F4",textured,draw),("F5",gpu_vsync,retry_vulkan),("F6",show_grid,draw),("F7",show_axes,draw),("F8",show_compass,toggle_compass)):
        win.bind("<"+key+">",lambda e,v=var,a=action:hot_toggle(v,a))
    camera_keys_down={}
    camera_repeat_job=[None]
    def repeat_camera_keys():
        camera_repeat_job[0]=None
        if renderer_closed or not camera_keys_down:return
        now=time.monotonic()
        for keycode,(action,started,next_step) in list(camera_keys_down.items()):
            if now<next_step:continue
            elapsed=now-started
            tier=0 if elapsed<.8 else 1 if elapsed<1.5 else 2 if elapsed<2.5 else 3
            # Position spans 8192 units versus 360 degrees for rotation.
            # Preserve single-press precision and scale only held repeats.
            steps=(1,12,60,180) if action[0]>=4 else (1,2,4,8)
            camera_step(action[0],action[1]*steps[tier])
            camera_keys_down[keycode]=(action,started,now+.05)
        if camera_keys_down:camera_repeat_job[0]=canvas.after(50,repeat_camera_keys)
    def clear_camera_keys(event=None):
        camera_keys_down.clear()
        if camera_repeat_job[0] is not None:
            canvas.after_cancel(camera_repeat_job[0])
            camera_repeat_job[0]=None
    def camera_key_press(event):
        key=event.keysym.lower()
        shifted=bool(event.state & 0x0001)
        arrows={'left':(5,-1) if shifted else (0,-1),
                'right':(5,1) if shifted else (0,1),
                'up':(6,1) if shifted else (1,-1),
                'down':(6,-1) if shifted else (1,1)}
        action=arrows.get(key) or {'a':(3,-1),'d':(3,1),'w':(4,1),'s':(4,-1)}.get(key)
        if action is None:return
        if event.keycode not in camera_keys_down:
            now=time.monotonic()
            camera_keys_down[event.keycode]=(action,now,now+.4)
            camera_step(*action)
            if camera_repeat_job[0] is None:
                camera_repeat_job[0]=canvas.after(50,repeat_camera_keys)
        return "break"
    def camera_key_release(event):
        camera_keys_down.pop(event.keycode,None)
        if not camera_keys_down:clear_camera_keys()
    canvas.bind("<KeyPress>",camera_key_press,add="+")
    canvas.bind("<KeyRelease>",camera_key_release,add="+")
    canvas.bind("<FocusOut>",clear_camera_keys,add="+")
    canvas.bind("<Configure>",redraw_after_resize);canvas.bind("<ButtonPress-1>",start)
    canvas.bind("<B1-Motion>",drag);canvas.bind("<ButtonPress-3>",start)
    canvas.bind("<Control-Button-1>",inspect_pixel)
    canvas.bind("<B3-Motion>",lambda e:drag(e,True));canvas.bind("<MouseWheel>",zoom)
    win.bind("<MouseWheel>",window_wheel,add="+")
    for overlay in (compass,radar,fps_overlay,*axis_labels):
        overlay.bind("<MouseWheel>",zoom)

    if appearance_source is not None:
        live=tk.StringVar()
        tk.Label(win,textvariable=live,wraplength=760).pack()
        # Explicit diagnostic bindings: material -> (group, decompressed PUP).
        slot_bindings={}
        original_materials=dict(materials)
        def bind_slot_material():
            dlg=compact_dialog(win);dlg.title("Bind original PUP to CAW material")
            mat=ttk.Combobox(dlg,state="readonly",values=list(materials));mat.pack()
            if materials:mat.current(0)
            _,rows=appearance_source()
            groups=[r for r in rows if r[7] and r[0] not in (0,21,31)]
            group=ttk.Combobox(dlg,state="readonly",values=[f"{r[0]}: {r[1]}" for r in groups]);group.pack()
            if groups:group.current(0)
            def apply():
                if mat.current()<0 or group.current()<0:return
                p=filedialog.askopenfilename(parent=dlg,filetypes=[("Decompressed PUP","*.pup"),("All files","*")])
                if not p:return
                try:
                    raw=Path(p).read_bytes()
                    pup_palette_image(raw, None)
                    slot_bindings[mat.get()]=(groups[group.current()][0],raw)
                    last_snapshot[0]=None
                    dlg.destroy()
                except (ValueError,OSError) as e:messagebox.showerror("PUP",str(e),parent=dlg)
            tk.Button(dlg,text="Bind decompressed original PUP",command=apply).pack()
        tk.Button(win,text="Bind CAW palette material (experimental)",command=bind_slot_material).pack()
        archive_bindings={}
        auto_bindings={}
        def bind_observed():
            folder=filedialog.askdirectory(parent=win,title="Folder containing CAW_PSX.BIG and selector correlation CSV")
            if not folder:return
            try:
                folder=Path(folder)
                blob=(folder/'CAW_PSX.BIG').read_bytes()
                assets={n.lower():blob[o:o+z] for n,o,z in big_entries(blob,occurrences=True)}
                allowed={'abs__':8,'hair_':3,'heads':2,'faces':2,'shirt':13,'pants':28,'boots':38,'kneep':36}
                lookup={}
                with (folder/'wcw_selector_resource_correlations.csv').open(encoding='utf-8',newline='') as f:
                    for r in csv.DictReader(f):
                        prefix=r['prefix'].lower();g=int(r['group'])
                        if allowed.get(prefix)!=g or int(r['in_sample_matches'])!=64:continue
                        lookup.setdefault((prefix,int(r['selector'])),set()).add(tuple(n.lower() for n in r['resources'].split(';') if n))
                dlg=compact_dialog(win);dlg.title("Observed original texture mapping")
                mat=ttk.Combobox(dlg,state='readonly',values=list(materials));mat.pack()
                prefix=ttk.Combobox(dlg,state='readonly',values=list(allowed));prefix.pack()
                index=tk.Spinbox(dlg,from_=0,to=15,width=5);index.pack()
                tk.Label(dlg,text="Choose material, resource family and occurrence index (zero based).").pack()
                if materials:mat.current(0)
                prefix.current(0)
                def apply():
                    try:
                        if mat.current()<0 or prefix.current()<0:return
                        family=prefix.get();i=int(index.get())
                        if not 0<=i<=15:raise ValueError("Invalid occurrence")
                        mapping={}
                        for (p,v),choices in lookup.items():
                            if p!=family or len(choices)!=1:continue
                            names=next(iter(choices))
                            if i>=len(names) or names[i] not in assets:continue
                            raw=assets[names[i]]
                            if raw[:2]==bytes((16,251)):raw=decode_refpack(raw)[0]
                            pup_palette_image(raw,None)
                            mapping[v]=raw
                        if not mapping:raise ValueError("No supported observed textures")
                        key=mat.get()
                        archive_bindings[key]=(allowed[family],mapping)
                        slot_bindings.pop(key,None)
                        last_snapshot[0]=None
                        dlg.destroy()
                    except (ValueError,OSError,KeyError) as e:messagebox.showerror("Observed mapping",str(e),parent=dlg)
                tk.Button(dlg,text="Bind all observed selector values",command=apply).pack()
            except (ValueError,OSError,KeyError) as e:messagebox.showerror("Observed mapping",str(e),parent=win)
        tk.Button(win,text="Auto-map original texture family",command=bind_observed).pack()
        def bind_archive_material():
            p=filedialog.askopenfilename(parent=win,filetypes=[("Original BIG archive","*.big"),("All files","*")])
            if not p:return
            try:
                archive=Path(p).read_bytes()
                entries={}
                def collect(blob,prefix="",depth=0):
                    if depth>4:raise ValueError("BIG nesting limit")
                    for n,o,z in big_entries(blob,occurrences=True):
                        payload=blob[o:o+z]
                        if n.lower().endswith(".pup"):
                            entries.setdefault(n.lower(),[]).append(payload)
                        elif payload[:4] in (b"BIGF",b"BIG4"):collect(payload,prefix+n+"/",depth+1)
                collect(archive)
                if not entries:raise ValueError("No PUP entries found")
            except (ValueError,OSError) as e:
                messagebox.showerror("Original textures",str(e),parent=win);return
            dlg=compact_dialog(win);dlg.title("Bind archive textures by selector")
            mat=ttk.Combobox(dlg,state="readonly",values=list(materials));mat.pack()
            if materials:mat.current(0)
            _,rows=appearance_source()
            groups=[r for r in rows if r[0] not in (0,21,31)]
            group=ttk.Combobox(dlg,state="readonly",values=[f"{r[0]}: {r[1]}" for r in groups]);group.pack()
            if groups:group.current(0)
            name=ttk.Combobox(dlg,values=sorted(entries),width=40);name.pack()
            tk.Label(dlg,text="Associate an exact original PUP with the current selector. Repeat for other values.").pack()
            def apply():
                if mat.current()<0 or group.current()<0:return
                try:
                    g=groups[group.current()][0]
                    row=next(r for r in appearance_source()[1] if r[0]==g)
                    choices=entries.get(name.get().lower(),[])
                    if not choices or any(b!=choices[0] for b in choices):raise ValueError("Missing or ambiguous PUP")
                    raw=choices[0]
                    if raw[:2]==b"\\x10\\xfb":raw=decode_refpack(raw)[0]
                    pup_palette_image(raw,None)
                    key=mat.get()
                    existing=archive_bindings.get(key)
                    mapping=dict(existing[1]) if existing and existing[0]==g else {}
                    mapping[row[3]]=raw
                    archive_bindings[key]=(g,mapping)
                    slot_bindings.pop(key,None)
                    last_snapshot[0]=None
                    dlg.destroy()
                except (ValueError,OSError) as e:messagebox.showerror("Original textures",str(e),parent=dlg)
            tk.Button(dlg,text="Bind current selector",command=apply).pack()
        tk.Button(win,text="Bind original BIG texture",command=bind_archive_material).pack()
        last_snapshot=[None]
        def sync_appearance():
            try:
                slot,rows=appearance_source()
                snapshot=tuple((r[0],r[3],r[7]) for r in rows)
                if snapshot!=last_snapshot[0]:
                    by_group={r[0]:r for r in rows}
                    for mat,(g,raw) in slot_bindings.items():
                        row=by_group[g]
                        params=[bytes.fromhex(v) for v in row[7]]
                        if len(params)!=raw[0]:
                            materials[mat]=original_materials[mat]
                            continue
                        materials[mat]=pup_palette_image(raw,params)
                    missing=[]
                    for mat,(g,mapping) in archive_bindings.items():
                        row=by_group[g]
                        raw=mapping.get(row[3])
                        if raw is None:
                            materials[mat]=original_materials[mat]
                            missing.append(mat)
                            continue
                        params=[bytes.fromhex(v) for v in row[7]]
                        materials[mat]=pup_palette_image(raw,params if len(params)==raw[0] else None)
                    last_snapshot[0]=snapshot
                    live.set(f"CAW slot {slot+1}: "+ " | ".join(f"{r[1]}={r[3]:02X}" for r in rows)+ (" | Unmapped textures: "+", ".join(missing) if missing else ""))
                    draw()
            except (ValueError,OSError,KeyError) as e:
                live.set("Appearance unavailable: "+str(e))
            if win.winfo_exists():win.after(500,sync_appearance)
        sync_appearance()


def roster_preview(parent):
    """Browse locally exported models by database record and costume."""
    win=compact_dialog(parent);win.title("Roster and costume preview")
    entries=roster()
    tk.Label(win,text="Select a wrestler and costume. Load your local OBJ/MTL/texture package.").pack(padx=12,pady=8)
    directory=tk.StringVar(value="")
    row=tk.Frame(win);row.pack(fill="x",padx=12)
    tk.Entry(row,textvariable=directory,width=55).pack(side="left",fill="x",expand=True)
    def choose():
        p=filedialog.askdirectory(parent=win)
        if p:directory.set(p)
    tk.Button(row,text="Model folder",command=choose).pack(side="right")
    names=ttk.Combobox(win,state="readonly",values=[f"{i:02d} — {name}" for i,name in entries],width=45)
    names.pack(pady=6);names.current(0)
    costume=ttk.Combobox(win,state="readonly",values=["Costume 1","Costume 2","Costume 3","Costume 4"],width=20)
    costume.pack(pady=6);costume.current(0)
    status=tk.StringVar()
    assigned={}
    def slot_key():return entries[names.current()][0],costume.current()
    def selected_path():
        i,j=slot_key()
        return assigned.get((i,j),roster_model_path(directory.get(),i,j))
    def bind_model():
        p=filedialog.askopenfilename(parent=win,title='Choose local model for selected costume',filetypes=[('Wavefront OBJ','*.obj')])
        if p:assigned[slot_key()]=Path(p);refresh()
    def available(p):return (bool(directory.get()) or slot_key() in assigned) and p.is_file()
    def refresh(*args):
        p=selected_path()
        status.set(str(p)+("\nAvailable" if available(p) else "\nModel not exported yet"))
    def open_model():
        p=selected_path()
        if not available(p):
            messagebox.showinfo("Roster preview","Choose a local model for this slot, or select a folder containing the costume packages.",parent=win);return
        model_preview(win,str(p))
    disc_resources=[None]
    disc_label=tk.StringVar(value='No game disc mounted')
    def mount_native_disc():
        p=filedialog.askopenfilename(parent=win,title='Mount local game disc',filetypes=[('BIN/CUE/ISO','*.bin *.cue *.iso')])
        if not p:return
        try:
            disc=PSXDisc(p)
            disc_resources[0]=RosterResources(disc,lambda d:big_entries(d,occurrences=True),lambda d:decode_refpack(d)[0])
            disc_label.set('Mounted: '+Path(p).name)
        except (ValueError,OSError) as exc:messagebox.showerror('Disc mount',str(exc),parent=win)
    def profile_path(i,j):
        return Path(os.environ.get('APPDATA',str(Path.home())))/'WCWBackstageAssaultSaveEditor'/'material_profiles'/f'costu{i*10+j:03d}.json'
    def preview_profile():
        assets=disc_resources[0]
        if assets is None:
            messagebox.showinfo('Saved binding','Mount a local BIN/CUE/ISO first.',parent=win);return
        try:
            i,j=slot_key();path=profile_path(i,j)
            if not path.is_file():
                messagebox.showinfo('Saved binding','No saved binding for this costume. Configure and save one in the native resource inspector.',parent=win);return
            if path.stat().st_size>1024*1024:raise ValueError('Binding profile too large')
            textures,preset=assets.costume(i,j)
            skin,_=assets.skin(preset)
            regions=assets.costume_regions(textures,preset,skin)
            textures=regions+textures+skin.layers
            record,atlas=restore_profile(json.loads(path.read_text(encoding='utf-8')),assets.geometry(),textures,
                                         lambda data:decode_asset_image(assets.decoded(data))[0], decode_resource=skin.image)
            import tempfile
            with tempfile.TemporaryDirectory() as folder:
                target=Path(folder)/'body.obj'
                atlas.image.save(Path(folder)/'atlas.png')
                (Path(folder)/'body.mtl').write_text('newmtl reference_atlas\nmap_Kd atlas.png\n',encoding='ascii')
                export_native_v3o_candidate(assets.decoded(record.data),target,atlas=True)
                model_preview(win,str(target))
        except Exception as exc:messagebox.showerror('Saved binding',str(exc),parent=win)
    def inspect_native():
        assets=disc_resources[0]
        if assets is None:
            messagebox.showinfo('Native resources','Mount a local BIN/CUE/ISO first.',parent=win);return
        try:
            i,j=slot_key()
            textures,preset=assets.costume(i,j)
            skin,palette_name=assets.skin(preset)
            composition_note='Ordered costume layers over native skin; mask recolouring and special cutouts not fully verified.'
            try:
                regions=assets.costume_regions(textures,preset,skin)
            except ValueError as exc:
                regions=[]
                composition_note=f'Composite unavailable: {exc}. Showing individual PUP diagnostics only.'
            individual=textures+skin.layers
            textures=regions+individual
            geometry=assets.geometry()
        except (ValueError,OSError) as exc:
            messagebox.showerror('Native resources',str(exc),parent=win);return
        dlg=managed_window(win);dlg.title(f'Native resource inspection — {entries[names.current()][1]} / Costume {j+1}')
        configure_preview_window(dlg)
        tk.Label(dlg,text=composition_note,wraplength=700).pack(fill='x')
        tk.Label(dlg,text=f'Native skin palette: {palette_name} | body selector {preset[0]}').pack(fill='x')
        tk.Label(dlg,text=f'40 raw selectors: {preset[:40].hex(" ")}',wraplength=700).pack(fill='x')
        def bind_materials():
            binding=managed_window(dlg);binding.title('Manual V3O / PUP atlas binding')
            configure_preview_window(binding)
            atlas=MaterialAtlas()
            tk.Label(binding,text='Diagnostic only: place composed body regions at explicit UV atlas coordinates; geometry association unverified.').pack(fill='x')
            controls=ttk.Frame(binding);controls.pack(fill='x')
            geo=ttk.Combobox(controls,state='readonly',values=[r.path for r in geometry],width=55)
            geo.pack(fill='x');geo.current(0) if geometry else None
            tex=ttk.Combobox(controls,state='readonly',values=[r.path for r in textures],width=55)
            tex.pack(fill='x');tex.current(0)
            position=ttk.Frame(controls);position.pack(fill='x')
            x=tk.IntVar(value=0);y=tk.IntVar(value=0)
            for label,var in [('Atlas X',x),('Atlas Y',y)]:
                ttk.Label(position,text=label).pack(side='left')
                ttk.Spinbox(position,from_=0,to=255,textvariable=var,width=5).pack(side='left')
            info=tk.StringVar(value='256 × 256 atlas; no textures placed')
            ttk.Label(binding,textvariable=info).pack(fill='x')
            viewer=ImagePreview(binding);viewer.pack(fill='both',expand=True)
            viewer.panes[0].set_image(atlas.image)
            def add():
                try:
                    record=textures[tex.current()]
                    image=skin.image(record)
                    atlas.place(image,x.get(),y.get(),record.path)
                    viewer.panes[0].set_image(atlas.image)
                    info.set(f'{len(atlas.regions)} texture regions | last: {image.width} × {image.height} at {x.get()}, {y.get()}')
                except Exception as exc:messagebox.showerror('Atlas placement',str(exc),parent=binding)
            def clear():
                atlas.clear();viewer.panes[0].set_image(atlas.image);info.set('Atlas cleared')
            def preview_bound():
                if geo.current()<0 or not atlas.regions:
                    messagebox.showinfo('Material binding','Choose geometry and place at least one texture.',parent=binding);return
                try:
                    import tempfile
                    with tempfile.TemporaryDirectory() as folder:
                        target=Path(folder)/'body.obj'
                        atlas.image.save(Path(folder)/'atlas.png')
                        (Path(folder)/'body.mtl').write_text('newmtl reference_atlas\nmap_Kd atlas.png\n',encoding='ascii')
                        export_native_v3o_candidate(assets.decoded(geometry[geo.current()].data),target,atlas=True)
                        model_preview(binding,str(target))
                except Exception as exc:messagebox.showerror('Bound preview',str(exc),parent=binding)
            def save_binding():
                if geo.current()<0 or not atlas.regions:
                    messagebox.showinfo('Save binding','Choose geometry and place at least one texture.',parent=binding);return
                try:
                    path=profile_path(i,j)
                    if path.exists() and not messagebox.askyesno('Replace binding','Replace this costume’s saved placement profile?',parent=binding):return
                    profile=binding_profile(geometry[geo.current()],textures,atlas)
                    path.parent.mkdir(parents=True,exist_ok=True)
                    import tempfile
                    with tempfile.NamedTemporaryFile(mode='w',encoding='utf-8',dir=path.parent,delete=False) as out:
                        temp=Path(out.name);json.dump(profile,out,indent=2)
                    try:temp.replace(path)
                    finally:temp.unlink(missing_ok=True)
                    info.set('Saved placement profile for selected costume')
                except Exception as exc:messagebox.showerror('Save binding',str(exc),parent=binding)
            ttk.Button(position,text='Save binding',command=save_binding).pack(side='left')
            ttk.Button(position,text='Place texture',command=add).pack(side='left')
            ttk.Button(position,text='Clear atlas',command=clear).pack(side='left')
            ttk.Button(position,text='Preview bound geometry',command=preview_bound).pack(side='left')
        ttk.Button(dlg,text='Bind textures to V3O (manual atlas)',command=bind_materials).pack(fill='x')
        tabs=ttk.Notebook(dlg);tabs.pack(fill='both',expand=True)
        for title,records,kind in ([('Composited body regions',regions,'region')] if regions else [])+[('Individual costume and skin PUPs',individual,'pup'),('Shared V3O geometry',geometry,'v3o')]:
            page=ttk.Frame(tabs);tabs.add(page,text=title)
            listbox=tk.Listbox(page,exportselection=False);listbox.pack(side='left',fill='both',expand=True)
            scroll=ttk.Scrollbar(page,orient='vertical',command=listbox.yview);scroll.pack(side='left',fill='y')
            listbox.configure(yscrollcommand=scroll.set)
            for record in records:listbox.insert('end',record.path)
            def preview(lb=listbox,rs=records,k=kind):
                selection=lb.curselection()
                if not selection:return
                record=rs[selection[0]]
                try:
                    if k=='v3o':
                        raw=assets.decoded(record.data)
                        import tempfile
                        with tempfile.TemporaryDirectory() as directory:
                            target=Path(directory)/'body.obj'
                            export_native_v3o_candidate(raw,target)
                            model_preview(dlg,str(target))
                    else:
                        image=skin.preview_image(record,individual=k!='region')
                        child=managed_window(dlg);child.title(record.path);configure_preview_window(child)
                        tk.Label(child,text=f'{image.width} × {image.height} | {palette_name} | '+('Ordered layer composite' if k=='region' else 'Individual layer diagnostic')).pack()
                        mirrored=tk.BooleanVar(master=child,value=skin.preview_mirrored(record))
                        viewer=ImagePreview(child)
                        def refresh_orientation():
                            viewer.panes[0].set_image(skin.preview_image(record,individual=k!='region',mirrored=mirrored.get()))
                        scaled_checkbox(child,text='Mirror horizontal (preview only; off = native atlas orientation)',variable=mirrored,command=refresh_orientation).pack(anchor='w')
                        viewer.pack(fill='both',expand=True);viewer.panes[0].set_image(image)
                except (ValueError,OSError,IndexError) as exc:messagebox.showerror('Resource preview',str(exc),parent=dlg)
                except Exception as exc:messagebox.showerror('Resource preview',str(exc),parent=dlg)
            ttk.Button(page,text='Preview selected resource',command=preview).pack(side='right',anchor='n')
            listbox.bind('<Double-Button-1>',lambda event,fn=preview:fn())
    tk.Button(win,text='Mount original BIN / CUE / ISO',command=mount_native_disc).pack(pady=4)
    tk.Label(win,textvariable=disc_label,wraplength=550).pack()
    tk.Button(win,text='Inspect selected costume native resources',command=inspect_native).pack(pady=4)
    tk.Button(win,text='Preview saved texture binding',command=preview_profile).pack(pady=4)
    names.bind("<<ComboboxSelected>>",refresh);costume.bind("<<ComboboxSelected>>",refresh)
    directory.trace_add("write",refresh)
    tk.Label(win,textvariable=status,wraplength=550).pack(pady=8)
    tk.Button(win,text="Choose local OBJ for selected costume",command=bind_model).pack(pady=4)
    tk.Button(win,text="Open selected model",command=open_model).pack(pady=8)
    tk.Button(win,text="Open stationary reference ZIP (diagnostic)",command=lambda:stationary_reference_preview(win)).pack(pady=4)
    refresh()

def display_scaling(root):
    """Resolution-aware UI scale with explicit override, independent of GPU quality."""
    settings_path=Path(os.environ.get('APPDATA',str(Path.home())))/'WCWBackstageAssaultSaveEditor'/'display.json'
    base=float(root.tk.call('tk','scaling'))
    # Use Windows DPI directly, not a second resolution-based multiplier.
    if sys.platform=='win32':
        import ctypes
        try:
            root.update_idletasks()
            get_dpi=ctypes.windll.user32.GetDpiForWindow
            get_dpi.argtypes=[ctypes.c_void_p];get_dpi.restype=ctypes.c_uint
            dpi=get_dpi(root.winfo_id())
            if dpi:base=dpi/72
        except (AttributeError,OSError):pass
    mode=tk.StringVar(master=root,value='Auto')
    percent=tk.IntVar(master=root,value=100)
    try:
        if settings_path.is_file() and settings_path.stat().st_size<=4096:
            config=json.loads(settings_path.read_text(encoding='utf-8'))
            if config.get('mode')=='Manual' and isinstance(config.get('percent'),int) and 50<=config['percent']<=300:
                mode.set('Manual');percent.set(config['percent'])
    except (OSError,ValueError,TypeError):pass
    def apply():
        target=base if mode.get()=='Auto' else (96/72)*max(.5,min(3.,percent.get()/100))
        root.tk.call('tk','scaling',target)
        return target*72/96
    apply()
    def dialog():
        win=compact_dialog(root);win.title('Display and interface scaling')
        win.transient(root);win.resizable(False,False)
        ttk.Label(win,text='Scales fonts, buttons and controls. Model render quality is separate.').pack(padx=12,pady=8)
        modes=ttk.Frame(win);modes.pack(fill='x',padx=12)
        ttk.Radiobutton(modes,text=f'Automatic (Windows DPI: {base*72/96*100:.0f}%)',variable=mode,value='Auto').pack(anchor='w')
        ttk.Radiobutton(modes,text='Manual',variable=mode,value='Manual').pack(anchor='w')
        tk.Scale(win,from_=50,to=300,resolution=5,orient='horizontal',variable=percent,label='Absolute interface scale (%)',length=320).pack(fill='x',padx=12)
        ttk.Label(win,text='For multi-monitor DPI changes, reopen the editor after changing Windows scaling.').pack(padx=12,pady=8)
        def save():
            try:
                settings_path.parent.mkdir(parents=True,exist_ok=True)
                settings_path.write_text(json.dumps({'mode':mode.get(),'percent':percent.get()}),encoding='utf-8')
            except OSError as e:
                messagebox.showwarning('Display settings',str(e),parent=win)
            apply();win.destroy()
            messagebox.showinfo('Display settings','Restart the editor to apply scaling consistently to all existing widgets.',parent=root)
        ttk.Button(win,text='Apply and save',command=save).pack(pady=(0,12))
    return dialog

def enable_windows_dpi():
    """Set DPI awareness before creating Tk windows; preserve manifest settings."""
    if sys.platform!='win32':return
    import ctypes
    try:
        if ctypes.windll.user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4)):return
    except (AttributeError,OSError):pass
    try:
        if ctypes.windll.shcore.SetProcessDpiAwareness(1)==0:return
    except (AttributeError,OSError):
        pass
    try:ctypes.windll.user32.SetProcessDPIAware()
    except (AttributeError,OSError):pass

def main():
    enable_windows_dpi()
    root=tk.Tk();root.title('WCW Save Research Editor v26');open_display=display_scaling(root)
    requested=float(root.tk.call('tk','scaling'))*72/96
    sw,sh=root.winfo_screenwidth(),root.winfo_screenheight()
    ui=fit_main_window(sw,sh,requested)
    root.tk.call('tk','scaling',ui*96/72)
    def px(n):return max(1,round(n*ui))
    width,height=px(1280),px(720)
    root.geometry(f'{width}x{height}+{max(0,(sw-width)//2)}+{max(0,(sh-height-px(48))//2)}')
    root.resizable(False,False)
    style=ttk.Style(root)
    style.configure('TButton',padding=(px(5),px(3)))
    style.configure('TCheckbutton',padding=px(2))
    style.configure('TScrollbar',arrowsize=px(14))
    # Treeview rowheight is a pixel metric, not automatically DPI-scaled.
    import tkinter.font as tkfont
    table_font=tkfont.nametofont('TkDefaultFont',root=root)
    heading_font=tkfont.nametofont('TkHeadingFont',root=root)
    row_height=max(px(24),table_font.metrics('linespace')+px(6))
    style.configure('Treeview',font=table_font,rowheight=row_height)
    style.configure('Treeview.Heading',font=heading_font,padding=(px(5),px(4)))
    data=None;baseline=None
    bar=tk.Frame(root);bar.pack(fill='x')
    status=tk.StringVar(value='Open a WCW save or memory card')
    header=ttk.Frame(root,padding=(px(8),px(6)));header.pack(fill='x')
    preview=ttk.LabelFrame(header,text='Save icon',padding=px(6));preview.pack(side='left',anchor='n')
    icon_size=px(128)
    icon=tk.Label(preview,width=icon_size,height=icon_size);placeholder=tk.PhotoImage(width=icon_size,height=icon_size)
    icon.configure(image=placeholder);icon.pack()
    metadata=ttk.LabelFrame(header,text='Save information',padding=px(8));metadata.pack(side='left',fill='both',expand=True,padx=(px(10),0))
    fields={}
    metadata_labels=[]
    for i,label in enumerate(('Title','File','Format','Product / identifier','Region','Save size / blocks','Icon frames','Game CRC16')):
        row=i%4;col=(i//4)*2
        key_label=ttk.Label(metadata,text=label+':');key_label.grid(row=row,column=col,sticky='nw',padx=(0,6),pady=3)
        fields[label]=tk.StringVar(value='—')
        value_label=ttk.Label(metadata,textvariable=fields[label],wraplength=px(320));value_label.grid(row=row,column=col+1,sticky='nw',padx=(0,16),pady=3)
        metadata_labels.append(value_label)
    metadata.columnconfigure(1,weight=1);metadata.columnconfigure(3,weight=1)
    def resize_metadata(event):
        width=max(px(45),(event.width-px(240))//2)
        for label in metadata_labels:
            if int(label.cget('wraplength'))!=width:label.configure(wraplength=width)
    metadata.bind('<Configure>',resize_metadata)
    ttk.Label(root,textvariable=status).pack(fill='x')
    hexframe=ttk.Frame(root);hexframe.pack(fill='both',expand=True)
    area=tk.Text(hexframe,font=('Consolas',11),wrap='none')
    scroll=ttk.Scrollbar(hexframe,orient='vertical',command=area.yview)
    horizontal=ttk.Scrollbar(hexframe,orient='horizontal',command=area.xview)
    area.configure(yscrollcommand=scroll.set,xscrollcommand=horizontal.set)
    scroll.pack(side='right',fill='y');horizontal.pack(side='bottom',fill='x');area.pack(fill='both',expand=True)
    palette_tags={
        'Header':'#475569','Icon':'#7e22ce','CRC':'#b91c1c',
        'Settings':'#854d0e','Unlocks':'#15803d','Scores':'#c2410c',
        'Progression?':'#0f766e','Identity':'#1d4ed8','Appearance':'#be185d',
        'Moveset':'#4338ca','Attributes':'#4d7c0f','Unknown':'#737373',
        'Padding?':'#64748b'}
    regions=[]
    def region(a,b,category,name):
        regions.append((a,b,category,name))
    for a,b,c,n in [
        (0,96,'Header','Save header'),(96,512,'Icon','Icon palette and frames'),
        (512,514,'CRC','General CRC'),(514,528,'Settings','General settings / format'),
        (640,648,'Unlocks','Wrestler flags'),(648,656,'Unlocks','Costume flags'),
        (656,658,'Unlocks','Move flags (research)'),(658,659,'Unlocks','Arena flags'),
        (0x298,0x29c,'Progression?','Progression mask A (bits 0–31)'),
        (0x29c,0x2a0,'Progression?','Progression mask B (bits 32–63)'),
        (0x3b8,0x3ba,'Progression?','Resettable 16-bit field'),
        (0x3ba,0x3bc,'Progression?','Indexed 16-bit bitmask'),
        (0x3bc,0x3be,'Progression?','16-bit accumulator'),
        (0x424,0x428,'Progression?','32-bit accumulator (+250 / +600)'),
        (0x428,0x42b,'Progression?','Candidate title holders'),
        (0x42b,0x437,'Progression?','Candidate state fields'),
        (0x478,0x480,'Progression?','Candidate packed state'),
        (0x500,0x502,'CRC','CAW CRC'),(0x502,0x504,'Header','CAW format'),
        (0x21c4,0x2200,'Padding?','CAW trailing bytes'),
        (0x2200,SIZE,'Padding?','Trailing region (unverified)')]:
        region(a,b,c,n)
    for index, name in VOLUME_CHANNELS:
        region(0x204+index,0x205+index,'Settings',name+' — internal value')
        region(0x208+index,0x209+index,'Settings',name+' — slider position')
    for i in range(51):
        a=0x3be+i*2
        region(a,a+2,'Progression?',f'Progression table entry {i+1}/51')
    for i in range(10):
        a=0x2a0+i*28
        region(a,a+28,'Scores',f'Hall of Champions record {i+1}')
    for i in range(8):
        a=0x504+i*0x398
        for lo,hi,c,n in [(0,44,'Identity','Names'),(0x30,0x34,'Identity','ID / state / points'),
                          (0x36,0x16c,'Moveset','Moveset'),(0x16c,0x171,'Attributes','Attributes'),
                          (0x171,0x19b,'Appearance','Selectors'),(0x1a0,0x398,'Appearance','Parameter storage')]:
            region(a+lo,a+hi,c,f'CAW {i+1}: {n}')
    lookup=[None]*SIZE
    for a,b,c,n in regions:
        for i in range(a,b):lookup[i]=(a,b,c,n)
    controls=ttk.Frame(root);controls.pack(fill='x',before=hexframe)
    coloured=tk.BooleanVar(value=True)
    detail=tk.StringVar(value='Hover over a byte for its offset and field')
    scaled_checkbox(controls,text='Colour hex',variable=coloured,command=lambda:show() if data is not None else None).pack(side='left')
    jump=ttk.Combobox(controls,state='readonly',width=16,values=['Header','Audio settings','Unlock flags','Progression mask','Hall of Champions','Progression table','Packed state']+[f'CAW {i+1}' for i in range(8)])
    jump.pack(side='left',padx=5)
    def go(event=None):
        if data is not None and jump.current()>=0:
            targets=[0,0x200,0x280,0x298,0x2a0,0x3be,0x478]+[0x504+i*0x398 for i in range(8)]
            a=targets[jump.current()]
            area.see(f'{a//16+1}.0')
    jump.bind('<<ComboboxSelected>>',go)
    legend=ttk.Frame(root);legend.pack(fill='x',before=hexframe)
    enabled={}
    for j,(c,colour) in enumerate(palette_tags.items()):
        enabled[c]=tk.BooleanVar(value=True)
        scaled_checkbox(legend,text=c,fg=colour,variable=enabled[c],command=lambda:show() if data is not None else None).grid(row=j//7,column=j%7,sticky='w')
        area.tag_configure(c,foreground=colour)
    area.tag_configure('changed',background='#fde68a',underline=True)
    area.tag_configure('field_selection',background='#bfdbfe')
    inspector=ttk.LabelFrame(root,text='Hex field inspector — hover over a byte',padding=(6,4))
    inspector.pack(fill='x',before=hexframe)
    detail_label=ttk.Label(inspector,textvariable=detail,wraplength=px(1050),justify='left')
    detail_label.pack(fill='x')
    inspector.bind('<Configure>',lambda event:detail_label.configure(wraplength=max(px(100),event.width-px(24))))
    def positions(i):
        line,col=divmod(i,16)
        return [(f'{line+1}.{6+3*col}',f'{line+1}.{8+3*col}'),
                (f'{line+1}.{55+col}',f'{line+1}.{56+col}')]
    def at_event(event):
        line,col=map(int,area.index(f'@{event.x},{event.y}').split('.'))
        if 6<=col<53 and (col-6)%3<2:k=(col-6)//3
        elif 55<=col<71:k=col-55
        else:return None
        i=(line-1)*16+k
        return i if 0<=i<SIZE else None
    hex_roster=dict(roster())
    hex_costumes={i:v[0] for i,v in costume_groups().items()}
    appearance_cache={}
    def hover(event):
        i=at_event(event)
        if data is None or i is None:return
        a,b,c,n=lookup[i] or (i,i+1,'Unknown','Unidentified byte')
        decoded=''
        if 0x204<=i<0x20c:
            index=(i-0x204)%4
            level=data[0x208+index]; internal=data[0x204+index]
            decoded=f'Slider: {level}/16 ({level*100/16:g}%); internal: {internal} (0x{internal:02X}); paired offsets: 0x{0x204+index:04X}, 0x{0x208+index:04X}'
        elif 0x280<=i<0x290:
            start=0x280 if i<0x288 else 0x288
            names=hex_roster if start==0x280 else hex_costumes
            decoded='; '.join(f'{names.get((i-start)*8+k, str((i-start)*8+k))}: {"locked" if data[i]&(1<<k) else "unlocked"}' for k in range(8))
        elif i==0x292:
            decoded='; '.join(f'{name}: {"locked" if data[i]&(1<<k) else "unlocked"}' for k,name in enumerate(ARENAS))
        elif 0x298<=i<0x2a0:
            mask=int.from_bytes(data[0x298:0x2a0],'little')
            bits=[k for k in range(64) if mask&(1<<k)]
            byte_index=i-0x298
            byte_bits=[byte_index*8+k for k in range(8) if data[i]&(1<<k)]
            decoded=f'Progression mask: {mask:016X}; {len(bits)}/64 flags set; points: {len(bits)*400:,}; set indices: {bits}\n'
            decoded+=f'This byte: flags {byte_index*8}–{byte_index*8+7}; set: {byte_bits}; contribution: {len(byte_bits)*400:,}'
        elif 0x2a0<=i<0x3b8:
            p=0x2a0+((i-0x2a0)//28)*28
            name=bytes(data[p+4:p+26]).split(b"\0",1)[0].decode("ascii",errors="replace")
            decoded=f'{name}: score {int.from_bytes(data[p:p+4],"little"):,}; candidate wrestler ID {data[p+26]}, flags {data[p+27]:02X}'
        elif 0x3b8<=i<0x428 and c=='Progression?':
            value=int.from_bytes(data[a:b],'little')
            decoded=f'Unsigned value: {value:,}'
            if a==0x3ba:decoded+=f'; set bits: {[k for k in range(16) if value&(1<<k)]}'
        elif 0x478<=i<0x480:
            p=0x478 if i<0x47c else 0x47c
            value=int.from_bytes(data[p:p+4],'little')
            decoded=f'Packed word: {value:08X}; nibbles (low to high): {[(value>>(4*k))&15 for k in range(8)]}'
            if p==0x478:
                counter=data[0x47a]&15
                rating=('TERRIBLE' if counter==0 else 'POOR' if counter==1 else 'FAIR' if counter<4 else 'GOOD' if counter<6 else 'HARDCORE')
                decoded+=f'; byte 0479 × 250: {data[0x479]*250:,}; candidate counter: {counter}; rating preview: {rating}; points preview: {counter*1000:,}'
        elif 0x504<=i<0x21c4:
            slot,rel=divmod(i-0x504,0x398)
            base,ident,other,attrs,points,ninth=caw_values(data,slot)
            if ident>=64 or other==255:decoded='Empty or uncertain record'
            elif rel<44:decoded=' / '.join(caw_names(data,slot))
            elif rel==0x30:decoded=f'Roster ID {ident}: {hex_roster.get(ident,"Unknown")}'
            elif rel==0x31:decoded=f'Unallocated points: {points}'
            elif 0x16c<=rel<0x171:decoded=f'Attributes: {attrs}; ninth nibble (research): {ninth}'
            elif 0x171<=rel<0x398:
                if slot not in appearance_cache:
                    try:appearance_cache[slot]=appearance_rows(data,slot)
                    except (OSError,ValueError,KeyError):appearance_cache[slot]=[]
                for g,label,o,v,count,choice,param,raw in appearance_cache[slot]:
                    if i==o:
                        decoded=f'{label}: {choice} (selector {v})';break
                    if param<=i<param+4*len(raw):
                        k=(i-param)//4
                        decoded=f'{label}: parameter {k+1}, raw {raw[k]}';break
        elif c=='CRC':
            decoded='; '.join(f'Stored {old:04X}, calculated {new:04X}' for p,old,new in checksums(data) if p==a)
        original=f' | Original: {baseline[i]:02X}' if baseline is not None and baseline[i]!=data[i] else ''
        detail.set(f'0x{i:04X}: {data[i]:02X} ({data[i]}) | {n} | 0x{a:04X}–0x{b-1:04X} ({b-a} bytes)'+original+('\\n'+decoded if decoded else ''))
    def select_field(event):
        i=at_event(event)
        if data is None or i is None:return
        a,b,_,_=lookup[i] or (i,i+1,'Unknown','Unknown')
        area.tag_remove('field_selection','1.0','end')
        selected=(0x204+(i-0x204)%4,0x208+(i-0x204)%4) if 0x204<=i<0x20c else range(a,b)
        for k in selected:
            for x,y in positions(k):area.tag_add('field_selection',x,y)
        hover(event)
    area.bind('<Motion>',hover)
    area.bind('<Button-1>',select_field,add='+')
    def show():
        appearance_cache.clear()
        view=area.yview()[0]
        area.config(state='normal');area.delete('1.0','end')
        area.insert('end','\n'.join(f'{i:04X}  '+data[i:i+16].hex(' ').upper()+'  '+''.join(chr(x) if 32<=x<127 else '.' for x in data[i:i+16]) for i in range(0,SIZE,16)))
        active={c for c,v in enabled.items() if v.get()} if coloured.get() else set()
        ranges={}
        for i in range(SIZE):
            c=lookup[i][2] if lookup[i] else 'Unknown'
            changed=baseline is not None and data[i]!=baseline[i]
            if c in active or changed:
                for x,y in positions(i):
                    if c in active:ranges.setdefault(c,[]).extend((x,y))
                    if changed:ranges.setdefault('changed',[]).extend((x,y))
        for tag,indices in ranges.items():
            for start in range(0,len(indices),2048):area.tag_add(tag,*indices[start:start+2048])
        area.config(state='disabled');area.yview_moveto(view)
        fields['Game CRC16'].set('Valid' if all(old==new for _,old,new in checksums(data)) else 'Needs repair on export')
    frames=[];frame_index=0
    def animate():
        nonlocal frame_index
        if frames:
            icon.configure(image=frames[frame_index%len(frames)]);frame_index+=1
        root.after(250,animate)
    def decode_icons():
        nonlocal frame_index
        icon.configure(image=placeholder);frames.clear();frame_index=0
        palette=[int.from_bytes(data[i:i+2],'little') for i in range(96,128,2)]
        for n in range(data[2]-0x10 if data[2] in (17,18,19) else 0):
            im=Image.new('RGBA',(16,16))
            for y in range(16):
                for x in range(16):
                    v=data[128+n*128+y*8+x//2];c=palette[(v>>(4*(x%2)))&15]
                    if c: im.putpixel((x,y),tuple(((c>>shift)&31)*255//31 for shift in (0,5,10))+(255,))
            frames.append(ImageTk.PhotoImage(im.resize((icon_size,icon_size),Image.Resampling.BICUBIC)))
        if frames: icon.configure(image=frames[0])
    def op():
        nonlocal data,baseline
        p=filedialog.askopenfilename(filetypes=[('PS1 saves and cards','*.sav *.mcd *.bin'),('All files','*')])
        if not p:return
        try:
            data=bytearray(load(p));baseline=bytes(data);decode_icons()
            title=bytes(data[4:68]).split(b'\x00',1)[0].decode('shift_jis',errors='replace').strip()
            fields['Title'].set(title or 'Untitled')
            fields['File'].set(Path(p).name)
            is_card=Path(p).stat().st_size==131072
            fields['Format'].set('PS1 memory card (extracted)' if is_card else 'PS1 RAW single save')
            fields['Product / identifier'].set('SLUS-01274 / WCWBSA' if is_card else 'SLUS-01274 / WCWBSA (expected)')
            fields['Region'].set('North America' if is_card else 'North America (expected)')
            fields['Save size / blocks'].set(f'{len(data):,} bytes / {data[3]} blocks (header)')
            fields['Icon frames'].set(str(len(frames)))
            show();status.set(p)
        except Exception as e:messagebox.showerror('Open',str(e))
    def edit():
        if data is None:return
        s=simpledialog.askstring('Edit byte','Hex offset and value, e.g. 0204 FF')
        if not s:return
        try:
            i,v=map(lambda x:int(x,16),s.split())
            if not editable(i) or not 0<=v<=255: raise ValueError("Protected header or invalid byte")
            data[i]=v;show()
        except Exception:messagebox.showerror('Edit','Invalid offset or byte')
    def settings():
        if data is None:return
        if any(data[0x208+i]>16 for i in range(4)):
            messagebox.showerror("Audio settings","Invalid volume slider in this save; no changes made.")
            return
        win=compact_dialog(root);win.title("Audio settings")
        win.transient(root);win.grab_set()
        vals={}
        for row,(index,name) in enumerate(VOLUME_CHANNELS):
            v=tk.IntVar(value=data[0x208+index]);vals[index]=v
            display=tk.StringVar()
            def refresh(*args,v=v,display=display):
                level=v.get(); internal=level*127//16
                display.set(f"{level}/16  |  {level*100/16:g}%  |  {internal} (0x{internal:02X})")
            v.trace_add('write',refresh);refresh()
            ttk.Label(win,text=name).grid(row=row,column=0,sticky='w',padx=6)
            ttk.Button(win,text='−',width=3,command=lambda v=v:v.set(max(0,v.get()-1))).grid(row=row,column=1)
            tk.Scale(win,from_=0,to=16,resolution=1,orient='horizontal',showvalue=False,variable=v,length=px(180)).grid(row=row,column=2,sticky='ew')
            ttk.Button(win,text='+',width=3,command=lambda v=v:v.set(min(16,v.get()+1))).grid(row=row,column=3)
            ttk.Label(win,textvariable=display).grid(row=row,column=4,sticky='w',padx=6)
        def defaults():
            for v in vals.values():v.set(12)
        def apply():
            changed=False
            for index,v in vals.items():
                level=v.get()
                if level!=data[0x208+index] or level*127//16!=data[0x204+index]:
                    set_setting(data,index,level);changed=True
            if changed:
                data[0x200:0x202]=crc16(data[0x202:0x280]).to_bytes(2,'little')
            show();win.destroy()
        buttons=ttk.Frame(win);buttons.grid(row=4,column=0,columnspan=5,pady=8)
        for label,fn in [('Restore defaults (75%)',defaults),('Apply',apply),('Cancel',win.destroy)]:
            ttk.Button(buttons,text=label,command=fn).pack(side='left',padx=4)
        win.columnconfigure(2,weight=1)
    def options():
        if data is None:return
        win=compact_dialog(root);win.title("Unlabelled binary options")
        vals=[tk.BooleanVar(value=bool(data[0x20C] & (1<<i))) for i in range(2)]
        for i,v in enumerate(vals):
            scaled_checkbox(win,text=f"Option {chr(65+i)} (bit {i})",variable=v).pack(anchor="w")
        def apply():
            for i,v in enumerate(vals):set_option(data,i,v.get())
            show();win.destroy()
        tk.Button(win,text="Apply",command=apply).pack()
    def wrestlers():
        if data is None:return
        win=compact_dialog(root);win.title("Wrestler unlocks — experimental");win.transient(root);win.grab_set()
        tk.Label(win,text="Checked = available candidate. Not yet tested in-game.").pack(pady=5)
        panel=tk.Frame(win);panel.pack();vals={}
        for i,name in roster():
            v=tk.BooleanVar(value=not bool(data[0x280+i//8]&(1<<(i%8))));vals[i]=v
            scaled_checkbox(panel,text=f"{i:02d} {name}",variable=v).grid(row=i%16,column=i//16,sticky="w")
        def all_available():
            for v in vals.values():v.set(True)
        def restore():
            for i,v in vals.items():v.set(not bool(baseline[0x280+i//8]&(1<<(i%8))))
        def apply():
            for i,v in vals.items():set_wrestler_locked(data,i,not v.get())
            show();win.destroy()
        buttons=tk.Frame(win);buttons.pack(pady=8)
        for label,fn in [("Unlock all 64 database IDs",all_available),("Restore original",restore),("Apply",apply),("Cancel",win.destroy)]:tk.Button(buttons,text=label,command=fn).pack(side="left")
    def costumes():
        if data is None:return
        win=compact_dialog(root);win.title("Costume unlocks — experimental");win.transient(root);win.grab_set()
        tk.Label(win,text="Checked = available candidate. All listed costumes share one bit per wrestler.").pack(pady=5)
        panel=tk.Frame(win);panel.pack();vals={}
        for i,(name,ids) in sorted(costume_groups().items()):
            v=tk.BooleanVar(value=not bool(data[0x288+i//8]&(1<<(i%8))));vals[i]=v
            scaled_checkbox(panel,text=f"{i:02d} {name} — costume IDs {', '.join(map(str,ids))}",variable=v).pack(anchor="w")
        def all_available():
            for v in vals.values():v.set(True)
        def restore():
            for i,v in vals.items():v.set(not bool(baseline[0x288+i//8]&(1<<(i%8))))
        def apply():
            for i,v in vals.items():set_costume_locked(data,i,not v.get())
            show();win.destroy()
        buttons=tk.Frame(win);buttons.pack(pady=8)
        for label,fn in [("Unlock all listed costumes",all_available),("Restore original",restore),("Apply",apply),("Cancel",win.destroy)]:tk.Button(buttons,text=label,command=fn).pack(side="left")
    def arenas():
        if data is None:return
        win=compact_dialog(root);win.title("Arena unlocks — experimental");win.transient(root);win.grab_set()
        tk.Label(win,text="Clear primary restrictions only; progression is preserved.").pack(pady=5)
        vals=[]
        for i,name in enumerate(ARENAS):
            v=tk.BooleanVar(value=False);vals.append(v)
            scaled_checkbox(win,text=name+ (" — restricted" if data[0x292]&(1<<i) else " — clear"),variable=v).pack(anchor="w")
        def apply():
            for i,v in enumerate(vals):
                if v.get():unlock_arena(data,i)
            show();win.destroy()
        def all_available():
            for v in vals:v.set(True)
        buttons=tk.Frame(win);buttons.pack(pady=8)
        for label,fn in [("Select all",all_available),("Apply unlocks",apply),("Cancel",win.destroy)]:tk.Button(buttons,text=label,command=fn).pack(side="left")
    def bonuses():
        if data is None:return
        win=compact_dialog(root);win.title("CAW bonus points — experimental");win.transient(root);win.grab_set()
        tk.Label(win,text="Candidate earned points; ID 63 protected. Caps use original seven attributes.").pack()
        panel=tk.Frame(win);panel.pack(); vals={}; rows=bonus_roster()
        for i,(name,cap) in sorted(rows.items()):
            cell=tk.Frame(panel);cell.grid(row=i%16,column=i//16,sticky="w",padx=5)
            tk.Label(cell,text=f"{i:02d} {name} ({cap})").pack(side="left")
            v=tk.StringVar(value=str(data[0x439+i]));vals[i]=v
            tk.Spinbox(cell,from_=0,to=cap,width=4,textvariable=v,state="disabled" if i==63 else "normal").pack(side="right")
        def fill():
            for i in range(63):vals[i].set(str(rows[i][1]))
        def restore():
            for i in range(63):vals[i].set(str(baseline[0x439+i]))
        def apply():
            trial=bytearray(data)
            try:
                for i in range(63):
                    v=int(vals[i].get())
                    if v!=data[0x439+i]:
                        if v==baseline[0x439+i]:trial[0x439+i]=v
                        else:set_bonus(trial,i,v)
            except ValueError as e:messagebox.showerror("Bonus points",str(e),parent=win);return
            data[:]=trial;show();win.destroy()
        buttons=tk.Frame(win);buttons.pack()
        for label,fn in [("Max all",fill),("Restore original",restore),("Apply",apply),("Cancel",win.destroy)]:tk.Button(buttons,text=label,command=fn).pack(side="left")
    def records():
        if data is None:return
        win=compact_dialog(root);win.title("CAW records — experimental");win.transient(root);win.grab_set()
        tk.Label(win,text="Empty or uncertain slots protected. Attribute names and ninth value unresolved.").pack(pady=5)
        def appearance(slot):
            try: rows=appearance_rows(data,slot)
            except (ValueError,OSError,KeyError) as e: messagebox.showerror("Appearance",str(e),parent=win);return
            dlg=compact_dialog(win);dlg.title(f"CAW slot {slot+1} — experimental appearance");dlg.transient(win)
            tk.Label(dlg,text="Candidate menu labels and item names; raw bytes are not interpreted as RGB.").pack()
            crc_label=tk.Label(dlg);crc_label.pack()
            tk.Button(dlg,text='Open slot-linked local 3D model',command=lambda:model_preview(dlg,appearance_source=lambda:(slot,appearance_rows(data,slot)))).pack()
            tk.Button(dlg,text='Open stationary reference ZIP (diagnostic)',command=lambda:stationary_reference_preview(dlg,lambda:(slot,appearance_rows(data,slot)))).pack()
            tk.Button(dlg,text='Open original V3O body',command=lambda:native_body_preview(dlg,lambda:(slot,appearance_rows(data,slot)))).pack()
            cols=('Group','Category','Save offset','Value','Count','Candidate item','Parameter offset','Raw parameters')
            frame=tk.Frame(dlg);frame.pack(fill='both',expand=True)
            tree=ttk.Treeview(frame,columns=cols,show='headings');scroll=ttk.Scrollbar(frame,orient='vertical',command=tree.yview);tree.configure(yscrollcommand=scroll.set)
            scroll.pack(side='right',fill='y');tree.pack(side='left',fill='both',expand=True)
            for c,w in zip(cols,(50,130,85,60,60,180,100,280)):tree.heading(c,text=c);tree.column(c,width=w,stretch=True)
            def refresh_appearance():
                nonlocal rows
                rows=appearance_rows(data,slot)
                selected=tree.selection()
                position=tree.yview()[0]
                for g,label,o,v,count,choice,param,raw in rows:
                    key=str(g)
                    values=(g,label,f'{o:04X}',f'{v:02X}',count,choice,f'{param:04X}',' / '.join(raw))
                    if tree.exists(key):tree.item(key,values=values)
                    else:tree.insert('', 'end',iid=key,values=values)
                if selected:tree.selection_set(selected)
                tree.yview_moveto(position)
                crc_label.configure(text='CRC16: '+ ' | '.join(f'{a:04X}: stored {old:04X}, calculated {new:04X}' for a,old,new in checksums(data)))
            def highlight_appearance(event=None):
                selected=tree.selection()
                if not selected:return
                area.tag_remove('field_selection','1.0','end')
                first=None
                for key in selected:
                    row=next((r for r in rows if r[0]==int(key)),None)
                    if row is None:continue
                    if first is None:first=row[2]
                    for k in [row[2],*range(row[6],row[6]+4*len(row[7]))]:
                        for x,y in positions(k):area.tag_add('field_selection',x,y)
                if first is not None:area.see(f'{first//16+1}.0')
            tree.bind('<<TreeviewSelect>>',highlight_appearance)
            refresh_appearance()
            def change_selector():
                selected=tree.selection()
                if not selected:return
                group=int(tree.item(selected[0],'values')[0])
                row=next(r for r in appearance_rows(data,slot) if r[0]==group)
                options=appearance_choices(group,row[4])
                if not options:
                    messagebox.showinfo('Appearance','Unidentified group is protected.',parent=dlg);return
                picker=compact_dialog(dlg);picker.title(row[1]);picker.transient(dlg);picker.grab_set()
                tk.Label(picker,text='Candidate original menu names; numeric IDs are authoritative for this editor.').pack(padx=10,pady=5)
                combo=ttk.Combobox(picker,state='readonly',width=55,values=[label for _,label in options]);combo.pack(padx=10,pady=5)
                if 0<=row[3]<len(options):combo.current(row[3])
                mode=tk.BooleanVar(value=False)
                scaled_checkbox(picker,text='Apply experimental default parameters',variable=mode).pack()
                def apply_choice():
                    idx=combo.current()
                    if idx<0:return
                    value=options[idx][0]
                    try:
                        if mode.get():set_appearance_with_defaults(data,slot,group,value)
                        else:set_appearance_selector(data,slot,group,value)
                    except (ValueError,OSError,KeyError) as e:messagebox.showerror('Appearance',str(e),parent=picker);return
                    picker.destroy();show();refresh_appearance();highlight_appearance()
                tk.Button(picker,text='Apply selection',command=apply_choice).pack(pady=5)
                tk.Button(picker,text='Cancel',command=picker.destroy).pack(pady=5)
            tk.Button(dlg,text='Experimental: choose named appearance item',command=change_selector).pack()
            def edit_colour():
                selected=tree.selection()
                if not selected:return
                group=int(tree.item(selected[0],'values')[0])
                row=next(r for r in appearance_rows(data,slot) if r[0]==group)
                if group in (0,21,31) or not row[7] or not 0<=row[3]<row[4]:
                    messagebox.showinfo('Colour','No safely mapped parameter for this selection.',parent=dlg);return
                picker=compact_dialog(dlg);picker.title('Experimental colour parameters');picker.transient(dlg);picker.grab_set()
                tk.Label(picker,text='Raw tint swatch only; not an in-game palette preview.').pack(padx=12,pady=5)
                combo=ttk.Combobox(picker,state='readonly',values=[f'Parameter {i+1}' for i in range(len(row[7]))]);combo.current(0);combo.pack()
                values=[tk.IntVar(value=0) for _ in range(4)]
                swatch=tk.Label(picker,width=30,height=3);swatch.pack(pady=6)
                raw=tk.Label(picker);raw.pack()
                def refresh(*args):
                    v=[x.get() for x in values]
                    swatch.configure(bg='#%02x%02x%02x'%tuple(v[:3]))
                    raw.configure(text='Raw: '+bytes(v).hex(' ').upper())
                for label,var in zip(('Red tint (candidate)','Green tint (candidate)','Blue tint (candidate)','Intensity'),values):
                    tk.Scale(picker,label=label,from_=0,to=255,orient='horizontal',length=320,variable=var,command=refresh).pack()
                def restore(*args):
                    for var,v in zip(values,bytes.fromhex(row[7][combo.current()])):var.set(v)
                    refresh()
                combo.bind('<<ComboboxSelected>>',restore);restore()
                def apply():
                    try:set_colour_parameter(data,slot,group,combo.current(),[v.get() for v in values])
                    except (ValueError,OSError,KeyError) as e:messagebox.showerror('Colour',str(e),parent=picker);return
                    picker.destroy();show();refresh_appearance();highlight_appearance()
                tk.Button(picker,text='Restore current bytes',command=restore).pack()
                tk.Button(picker,text='Apply experimental parameter',command=apply).pack()
                tk.Button(picker,text='Cancel',command=picker.destroy).pack()
            tk.Button(dlg,text='Experimental: edit colour parameter',command=edit_colour).pack()
            def selective_copy():
                names=roster()
                slots=[i for i in range(8) if i!=slot and caw_values(data,i)[1]<64 and caw_values(data,i)[2]!=255]
                picker=compact_dialog(dlg);picker.title('Selective appearance transfer');picker.transient(dlg);picker.grab_set()
                source=ttk.Combobox(picker,state='readonly',width=45,values=[f'Original {i:02d} — {n}' for i,n in names]+[f'CAW slot {i+1}' for i in slots]);source.current(0);source.pack()
                variant=ttk.Combobox(picker,state='readonly',values=['Costume 1','Costume 2','Costume 3','Costume 4']);variant.current(0);variant.pack()
                flags={g:tk.BooleanVar(value=False) for g,*_ in rows if g not in (0,21,31)}
                panel=tk.Frame(picker);panel.pack()
                for j,(g,label,*_) in enumerate(r for r in rows if r[0] in flags):
                    scaled_checkbox(panel,text=label,variable=flags[g]).grid(row=j%13,column=j//13,sticky='w')
                base_groups={1,2,3,8,11,39}
                clothing={4,7,13,14,15,16,18,19,20,22,23,24,25,28,29,30,32,33,36,37,38}
                def select_set(gs):
                    for g,v in flags.items():v.set(g in gs)
                buttons=tk.Frame(picker);buttons.pack()
                for label,gs in [('Base appearance',base_groups),('Clothing',clothing),('All mapped',set(flags)),('Clear',set())]:
                    tk.Button(buttons,text=label,command=lambda gs=gs:select_set(gs)).pack(side='left')
                params=tk.BooleanVar(value=True)
                scaled_checkbox(picker,text='Copy associated raw colour parameters',variable=params).pack()
                tk.Label(picker,text='Experimental mappings. Body size and length fields are not copied.').pack()
                def apply():
                    groups=[g for g,v in flags.items() if v.get()]
                    if not groups:return
                    try:
                        idx=source.current()
                        snapshot=bytearray(data)
                        if idx<len(names):
                            import_costume_preset(snapshot,slot,names[idx][0],variant.current())
                            src=(snapshot,slot)
                        else:src=(snapshot,slots[idx-len(names)])
                        copy_appearance_groups(data,slot,src,groups,params.get())
                    except (ValueError,OSError,KeyError) as e:messagebox.showerror('Appearance transfer',str(e),parent=picker);return
                    picker.destroy();show();refresh_appearance();highlight_appearance()
                tk.Button(picker,text='Apply selected features',command=apply).pack(pady=5)
                tk.Button(picker,text='Cancel',command=picker.destroy).pack()
            tk.Button(dlg,text='Selective appearance transfer',command=selective_copy).pack()
            def restore_feature():
                groups=[int(tree.item(i,'values')[0]) for i in tree.selection()]
                if not groups:return
                names=roster()
                picker=compact_dialog(dlg);picker.title('Restore selected features from original preset');picker.transient(dlg);picker.grab_set()
                tk.Label(picker,text='Choose the original wrestler and costume to restore from. Only selected rows will change.').pack(padx=10,pady=6)
                choice=ttk.Combobox(picker,state='readonly',values=[f'{i:02d} — {name}' for i,name in names],width=42);choice.current(0);choice.pack()
                variant=ttk.Combobox(picker,state='readonly',values=['Costume 1','Costume 2','Costume 3','Costume 4']);variant.current(0);variant.pack()
                def apply():
                    try:
                        snapshot=bytearray(data)
                        import_costume_preset(snapshot,slot,names[choice.current()][0],variant.current())
                        copy_appearance_groups(data,slot,(snapshot,slot),groups,True)
                    except (ValueError,OSError,KeyError) as e:messagebox.showerror('Restore features',str(e),parent=picker);return
                    picker.destroy();show();refresh_appearance();highlight_appearance()
                tk.Button(picker,text='Restore selected features',command=apply).pack(pady=6)
                tk.Button(picker,text='Cancel',command=picker.destroy).pack()
            tk.Button(dlg,text='Restore selected rows from original preset',command=restore_feature).pack()
            def import_preset():
                names=roster()
                picker=compact_dialog(dlg);picker.title('Experimental original costume preset');picker.transient(dlg);picker.grab_set()
                choice=ttk.Combobox(picker,state='readonly',values=[f'{i:02d} — {name}' for i,name in names],width=38);choice.current(0);choice.pack(padx=10,pady=8)
                variant=ttk.Combobox(picker,state='readonly',values=['Preset 1','Preset 2','Preset 3','Preset 4']);variant.current(0);variant.pack()
                def apply():
                    if not messagebox.askyesno('Experimental import','Replace appearance selectors and associated parameters? In-game compatibility is untested.',parent=picker):return
                    try:import_costume_preset(data,slot,names[choice.current()][0],variant.current())
                    except (ValueError,OSError,KeyError) as e:messagebox.showerror('Preset',str(e),parent=picker);return
                    picker.destroy();show();refresh_appearance();highlight_appearance()
                tk.Button(picker,text='Apply preset',command=apply).pack(pady=8)
            tk.Button(dlg,text='Experimental: import original costume preset',command=import_preset).pack()
            tk.Button(dlg,text='Close',command=dlg.destroy).pack()
        def movesets(slot):
            dlg=compact_dialog(win);dlg.title(f"Experimental move-set transfer — slot {slot+1}");dlg.transient(win);dlg.grab_set()
            original=get_moveset(data,slot)
            names=roster()
            sources=[i for i in range(8) if i!=slot and caw_values(data,i)[1]<64 and caw_values(data,i)[2]!=255]
            choices=[f"Original {i:02d} — {name}" for i,name in names]+[f"CAW slot {i+1}" for i in sources]
            picker=ttk.Combobox(dlg,state='readonly',values=choices,width=42);picker.current(0);picker.pack(padx=10,pady=8)
            def apply():
                if not messagebox.askyesno('Experimental transfer','Replace 310 bytes (including additional motion)? Individual field meanings and in-game compatibility remain unverified.',parent=dlg):return
                try:
                    i=picker.current()
                    if i<len(names):import_moveset(data,slot,names[i][0])
                    else:set_moveset(data,slot,get_moveset(data,sources[i-len(names)]))
                    show()
                except (ValueError,OSError) as e:messagebox.showerror('Move set',str(e),parent=dlg)
            def backup():
                path=filedialog.asksaveasfilename(parent=dlg,defaultextension='.moveset')
                if path:
                    try:
                        with open(path,'xb') as out:out.write(get_moveset(data,slot))
                    except (ValueError,OSError) as e:messagebox.showerror('Backup',str(e),parent=dlg)
            def restore():
                set_moveset(data,slot,original);show()
            def load_backup():
                path=filedialog.askopenfilename(parent=dlg,filetypes=[('Move-set backup','*.moveset')])
                if path and messagebox.askyesno('Experimental restore','Replace current region with backup? Legacy 308-byte backups preserve the additional motion.',parent=dlg):
                    try:set_moveset(data,slot,Path(path).read_bytes());show()
                    except (ValueError,OSError) as e:messagebox.showerror('Restore',str(e),parent=dlg)
            for label,fn in [('Apply selected source',apply),('Export backup',backup),('Import backup',load_backup),('Restore opening state',restore),('Close',dlg.destroy)]:tk.Button(dlg,text=label,command=fn).pack(pady=3)
        def edit_slot(slot):
            base,ident,other,attrs,points,ninth=caw_values(data,slot)
            dlg=compact_dialog(win);dlg.title(f"CAW slot {slot+1}");dlg.transient(win);dlg.grab_set()
            names=[tk.StringVar(value=n) for n in caw_names(data,slot)]
            for i,var in enumerate(names):
                tk.Label(dlg,text=f"Name {i+1}").grid(row=12+i,column=0)
                tk.Entry(dlg,textvariable=var,width=24).grid(row=12+i,column=1)
            sync=tk.BooleanVar(value=False)
            scaled_checkbox(dlg,text="Synchronise both names",variable=sync).grid(row=14,columnspan=2)
            def apply_names():
                try:
                    set_caw_names(data,slot,names[0].get(),names[0].get() if sync.get() else names[1].get())
                except ValueError as e:messagebox.showerror("Names",str(e),parent=dlg);return
                show();dlg.destroy();win.destroy()
            tk.Button(dlg,text="Apply names only",command=apply_names).grid(row=15,columnspan=2)
            vals=[]
            for i,v in enumerate(attrs+[points]):
                tk.Label(dlg,text=f"Attribute {i+1}" if i<8 else "Unallocated points").grid(row=i,column=0)
                var=tk.StringVar(value=str(v));vals.append(var)
                tk.Spinbox(dlg,from_=0,to=15 if i<8 else 70,textvariable=var,width=6).grid(row=i,column=1)
            tk.Label(dlg,text=f"Ninth value: {ninth} (read only)").grid(row=9,columnspan=2)
            exp=tk.BooleanVar(value=False)
            scaled_checkbox(dlg,text="Experimental: allow 11–15 and exceed combined 70",variable=exp).grid(row=10,columnspan=2)
            def apply():
                try:
                    numbers=[int(v.get()) for v in vals]
                    if exp.get() and not messagebox.askyesno("Experimental","Gameplay compatibility unknown. Continue?",parent=dlg):return
                    set_caw(data,slot,numbers[:8],numbers[8],exp.get())
                except ValueError as e:messagebox.showerror("CAW",str(e),parent=dlg);return
                show();dlg.destroy();win.destroy()
            tk.Button(dlg,text="Apply",command=apply).grid(row=11,column=0)
            tk.Button(dlg,text="Cancel",command=dlg.destroy).grid(row=11,column=1)
        for slot in range(8):
            base,ident,other,attrs,points,ninth=caw_values(data,slot)
            row=tk.Frame(win);row.pack(fill="x")
            tk.Label(row,text=f"Slot {slot+1} | {base:04X} | IDs {ident:02X}/{other:02X} | {attrs} + {points} | ninth {ninth}").pack(side="left")
            tk.Button(row,text="Move set",state="disabled" if ident>=64 or other==255 else "normal",command=lambda i=slot:movesets(i)).pack(side="right")
            tk.Button(row,text="Appearance",state="disabled" if ident>=64 or other==255 else "normal",command=lambda i=slot:appearance(i)).pack(side="right")
            tk.Button(row,text="Edit",state="disabled" if ident>=64 or other==255 else "normal",command=lambda i=slot:edit_slot(i)).pack(side="right")
    def resource_map():
        win=compact_dialog(root);win.title("CAW resource research — candidate mappings")
        ttk.Label(win,text="Read-only cross-reference. Archive names are expected, not verified loads.").pack(pady=5)
        cols=("index","name","id","attire0","attire1","attire2","attire3","evidence")
        tree=ttk.Treeview(win,columns=cols,show="headings",height=22)
        for col,width in zip(cols,(55,170,45,105,105,105,105,150)):
            tree.heading(col,text=col);tree.column(col,width=width)
        scroll=ttk.Scrollbar(win,orient="vertical",command=tree.yview)
        tree.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right",fill="y");tree.pack(fill="both",expand=True)
        path=RESOURCE_DIR/"WCW_shared_wrestler_map.csv"
        try:
            with path.open(newline="",encoding="utf-8") as f:
                for r in csv.DictReader(f):
                    tree.insert("","end",values=[r[k] for k in ("save_database_index","name","internal_id_candidate","attire_0_expected","attire_1_expected","attire_2_expected","attire_3_expected","association_evidence")])
        except (OSError,KeyError) as e:messagebox.showerror("Resource map",str(e),parent=win)
        def export():
            p=filedialog.asksaveasfilename(parent=win,defaultextension=".csv",initialfile=path.name)
            if p:
                try:
                    with open(p,"xb") as f:f.write(path.read_bytes())
                except OSError as e:messagebox.showerror("Export",str(e),parent=win)
        ttk.Button(win,text="Export resource map",command=export).pack(pady=5)
    def save():
        if data is None:return
        if data[:START]!=baseline[:START]: raise ValueError("Protected header changed")
        if bytes(data)!=baseline and not messagebox.askyesno('Experimental','Both known checksums will be recalculated. Gameplay field meanings are still experimental. Export?'):return
        output=repair(data)
        p=filedialog.asksaveasfilename(defaultextension='.sav',initialfile='WCWBackstageAssault.sav')
        if p:
            try:
                with open(p,'xb') as f:f.write(output)
            except Exception as e:messagebox.showerror('Save',str(e))
    def compare():
        if data is None:return
        p=filedialog.askopenfilename()
        if not p:return
        try:rows=[r for r in diff(data,load(p)) if int(r[0],16)>=START]
        except Exception as e:messagebox.showerror('Compare',str(e));return
        q=filedialog.asksaveasfilename(defaultextension='.csv')
        if q:
            with open(q,'w',newline='') as f:w=csv.writer(f);w.writerow(['offset','current','comparison','xor_bits']);w.writerows(rows)
        status.set(f'{len(rows)} changed bytes')
    def inspect():
        if data is None:return
        d=data[START:];messagebox.showinfo('Research diagnostics',f'Payload: {len(d)} bytes\nCRC32 (diagnostic): {zlib.crc32(d):08X}\nByte sum: {sum(d):08X}\nChanged payload bytes: {sum(a!=b for a,b in zip(data[START:],baseline[START:]))}\nGame checksums:\n'+ '\n'.join(f'{a:04X}: stored {old:04X}, calculated {new:04X}' for a,old,new in checksums(data)) + f'')
    def bit_edit():
        if data is None:return
        s=simpledialog.askstring('Toggle bit','Hex offset and bit number (0-7), e.g. 0204 3')
        if not s:return
        try:
            a,b=s.split();i=int(a,16);bit=int(b)
            if not editable(i) or not 0<=bit<=7:raise ValueError()
            data[i]^=1<<bit;show()
        except ValueError:messagebox.showerror('Edit','Invalid offset or bit')
    def reset():
        if data is not None and messagebox.askyesno('Reset','Discard all edits?'):
            data[:]=baseline;show()
    animate()
    responsive_actions(bar, [('Display scale',open_display),('Open',op),('Audio settings',settings),('Options',options),('Wrestlers',wrestlers),('Costumes',costumes),('Arenas',arenas),('CAW bonuses',bonuses),('CAW Editor',records),('Resource map',resource_map),('Game Assets',lambda:game_assets(root)),('3D Preview',lambda:model_preview(root)),('Roster Preview',lambda:roster_preview(root)),('Edit byte',edit),('Toggle bit',bit_edit),('Reset',reset),('Diagnostics',inspect),('Export 16 KiB',save),('Compare / CSV',compare)])
    root.mainloop()
if __name__=='__main__':
    if '--self-test' in sys.argv:
        assert len(roster()) == 64
        assert (RESOURCE_DIR / 'moveset_presets.bin').stat().st_size == 64 * 310
        assert (RESOURCE_DIR / 'costume_presets.bin').stat().st_size == 64 * 4 * 246
        for name in ('WCW_costume_unlock_table.csv', 'group_mapping.csv', 'menu_choices.csv', 'menu_groups.csv', 'default_parameters.bin'):
            assert (RESOURCE_DIR / name).stat().st_size > 0
    else:
        main()

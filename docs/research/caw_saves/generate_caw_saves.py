#!/usr/bin/env python3
"""Generate experimental USA SLUS-01274 custom-template overrides from an existing clean save.
No disc assets or original save are distributed by this script.
"""
import argparse,csv,hashlib,json,re,struct,zipfile
from pathlib import Path
SIZE=16384
BASE=0x504
STRIDE=0x398
REGIONS=((0x200,0x280),(0x500,0x2200))
TEMPLATES={"male":[12,14,16,17],"female":[13,15]}
SPECIAL={bytes.fromhex(x) for x in ("94101000","2952d680","05170400")}
def require(condition,message):
    if not condition: raise ValueError(message)
def crc16(data):
    crc=0xfbea
    for byte in data:
        crc ^= byte
        for _ in range(8): crc=(crc>>1)^(0xa001 if crc&1 else 0)
    return crc
def check(data):
    return len(data)==SIZE and data[:2]==b"SC" and all(
        struct.unpack_from("<H",data,a)[0]==crc16(data[a+2:b]) for a,b in REGIONS)
def repair(data):
    for a,b in REGIONS:struct.pack_into("<H",data,a,crc16(data[a+2:b]))
def get_pch(blob):
    require(blob[:4]==b"BIGF","Expected DATA.BIG BIGF")
    off=16
    for _ in range(struct.unpack_from(">I",blob,8)[0]):
        start,size=struct.unpack_from(">II",blob,off)
        end=blob.index(0,off+8)
        name=blob[off+8:end].lower()
        if name==b"wrestler.pch":
            p=blob[start:start+size]
            require(len(p)>=12+64*508 and p[:12]==struct.pack("<4sII",b"KCHR",64,508),"Wrong wrestler.pch revision")
            return [p[12+508*i:12+508*(i+1)] for i in range(64)]
        off=end+1
    raise ValueError("Missing wrestler.pch")
def read_csv(path):return list(csv.DictReader(path.open(newline="",encoding="utf-8")))
def sha(data):return hashlib.sha256(data).hexdigest()
def slug(s):return re.sub(r"[^a-z0-9]+","_",s.lower()).strip("_")
def rgba_params(x):
    require(len(x)%4==0,"Invalid parameters")
    return b"".join(b"\0"*4 if x[i:i+4] in SPECIAL else x[i:i+4] for i in range(0,len(x),4))
def card(data):
    # Standard raw 128KiB memory card, allocated two-block chain, untouched game data.
    d=bytearray(131072)
    def frame(i,payload):
        f=bytearray(128);f[:len(payload)]=payload
        for v in f[:127]:f[127]^=v
        d[i*128:(i+1)*128]=f
    frame(0,b"MC")
    for i in range(1,16):
        b=bytearray(127)
        b[0]=0x51 if i==1 else 0x53 if i==2 else 0xa0
        b[8:10]=b"\x01\x00" if i==1 else b"\xff\xff"
        if i==1:
            struct.pack_into("<I",b,4,SIZE)
            b[10:27]=b"BASLUS-01274WCWBSA"
        frame(i,b)
    for i in range(16,36): frame(i,b"\xff"*4)
    d[8192:24576]=data
    return d
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ("base","data-big","color-bin","resources","recipes","out"): ap.add_argument("--"+name,required=True,type=Path)
    a=ap.parse_args()
    base=a.base.read_bytes()
    require(check(base),"Expected checksum-valid 16KiB USA save")
    require(all(base[BASE+i*STRIDE+0x30]==base[BASE+i*STRIDE+0x33]==255 for i in range(8)),"Refusing to overwrite occupied CAW records; use a clean save copy")
    pch=get_pch(a.data_big.read_bytes())
    res=a.resources
    groups=read_csv(res/"group_mapping.csv")
    require(len(groups)==40 and [int(x["group"]) for x in groups]==list(range(40)),"Wrong group table")
    choices={(int(x["candidate_group"]),int(x["menu_index"])):x for x in read_csv(res/"menu_choices.csv")}
    part_info={(int(x["group_id"]),int(x["menu_index"])):x for x in read_csv(res/"unlocks"/"parts.csv")}
    moves={int(x["move_id"]):x for x in read_csv(res/"unlocks"/"moves.csv")}
    roster=read_csv(res/"unlocks"/"roster.csv")
    preset=(res/"costume_presets.bin").read_bytes()
    move_db=(res/"moveset_presets.bin").read_bytes()
    require(len(preset)==64*984 and len(move_db)==64*310,"Invalid databases")
    require(all(p[42:350]+p[494:496]==move_db[i*310:(i+1)*310] for i,p in enumerate(pch)),"PCH moveset mismatch")
    require([pch[i][502] for i in range(12,18)]==[59,60,61,62,63,2],"Wrong custom IDs")
    defaults=a.color_bin.read_bytes()
    offsets=[];cursor=0
    for g in groups:
        offsets.append(cursor);cursor+=int(g["candidate_count"])*int(g["parameter_count"])*4
    require(cursor==len(defaults)==7144,"Unexpected cawcolor.bin length")
    require(not a.out.exists(),"Output already exists")
    a.out.mkdir(parents=True)
    recipes=json.loads(a.recipes.read_text())
    require(len({r["name"] for r in recipes})==len(recipes),"Duplicate names")
    manifest=[];menu=[];moves_out=[]
    def create_record(r,row):
        p=pch[row]; ident=p[502]
        d=bytearray(STRIDE)
        name=r["name"].upper().encode("ascii")
        require(0<len(name)<=21,"Name too long: "+r["name"])
        d[:len(name)]=d[22:22+len(name)]=name
        # FLUFF 800BEDA4..800BEEFC -> 800C94C0..800C982C, SLUS 8001B4A8.
        d[0x2d]=p[0x12] # height raw
        d[0x2e:0x30]=p[0x10:0x12] # weight raw
        d[0x30]=d[0x32]=ident
        d[0x31]=base[0x439+ident]
        d[0x33]=0
        d[0x34:0x36]=p[0x1f4:0x1f6]
        attrs=p[0x1e:0x27]
        for i in range(4):d[0x16c+i]=(attrs[i*2]&15)|((attrs[i*2+1]&15)<<4)
        d[0x170]=attrs[8]&15
        # Use a stock moveset; only replace exact matching moves with same attack-category IDs.
        donor=r["moveset_row"]
        packed=list(struct.unpack_from("<155H",move_db,donor*310))
        replacements={int(k):v for k,v in r["substitutions"].items()}
        for old,new in replacements.items():
            require(old in packed,"Missing replacement source: "+r["name"])
            require(moves[old]["name"].split(" - ")[0]==moves[new]["name"].split(" - ")[0],"Move category mismatch")
        for i,old in enumerate(packed):
            if old in replacements: packed[i]=replacements[old]
        struct.pack_into("<155H",d,0x36,*packed)
        require(len(r["selectors"])==40,"Missing selector")
        for i,(g,v) in enumerate(zip(groups,r["selectors"])):
            n=int(g["parameter_count"])*4
            require(0<=v<int(g["candidate_count"]),"Out-of-range selector")
            dest=int(g["selector_destination"],16);p_dest=int(g["parameter_destination"],16)
            if int(g["flag"]):
                d[dest]=10 # stock default length; runtime converts from trailing zero
                continue
            d[dest]=v
            raw=defaults[offsets[i]+v*n:offsets[i]+(v+1)*n] if v else bytes(n)
            # Instead of inventing colour codes, reuse unchanged stock hair parameter.
            if i==3 and r["hair_colour_donor"] is not None:
                raw=preset[r["hair_colour_donor"]*984+52:r["hair_colour_donor"]*984+56]
            d[p_dest:p_dest+n]=rgba_params(raw)
        require(d[0x174]!=0,"Hair selector must be normalized")
        return d,packed
    def emit(name,items,folder):
        data=bytearray(base)
        used=set()
        for i,(r,row) in enumerate(items):
            require(row in TEMPLATES[r["gender"]] and row not in used,"Invalid template assignment")
            used.add(row)
            d,packed=create_record(r,row)
            data[BASE+i*STRIDE:BASE+(i+1)*STRIDE]=d
            ident=pch[row][502]
            # Custom identity and only known locks referenced by the chosen moveset.
            data[0x280+ident//8]&=~(1<<(ident%8))
            for mid in set(packed):
                m=moves.get(mid)
                if m and m["save_offset"] and m["mask"]:
                    data[int(m["save_offset"],16)] &= ~int(m["mask"],16)
        repair(data)
        require(check(data),"Checksum failure")
        allowed=set(range(0x500,0x502))|set(range(0x280,0x288))|{int(m["save_offset"],16) for m in moves.values() if m["save_offset"]}|set(range(BASE,BASE+len(items)*STRIDE))
        require(all(i in allowed for i,(x,y) in enumerate(zip(data,base)) if x!=y),"Unexpected unrelated modification")
        dest=a.out/folder;dest.mkdir(exist_ok=True)
        stem=dest/name
        stem.with_suffix(".sav").write_bytes(data)
        stem.with_suffix(".mcd").write_bytes(card(data))
        manifest.append({"name":name,"folder":folder,"slots":[{"slot":i+1,"template":roster[row]["wrestler"],"template_id":pch[row][502],"costume":0,"name":r["name"]} for i,(r,row) in enumerate(items)],"sav_sha256":sha(data),"mcd_sha256":sha(card(data)),"crc_0200":data[0x200:0x202].hex(),"crc_0500":data[0x500:0x502].hex()})
    for r in recipes:
        row=TEMPLATES[r["gender"]][0]
        emit(slug(r["name"]),[(r,row)],"individual")
        d,packed=create_record(r,row)
        for i,(g,v) in enumerate(zip(groups,r["selectors"])):
            opt=choices.get((i,v))
            inf=part_info.get((i,v),{})
            n=int(g["parameter_count"])*4;p_dest=int(g["parameter_destination"],16)
            menu.append(dict(name=r["name"],group=i,category=opt["label"] if opt else ("BODY" if i==0 else "LENGTH"),menu_index=v,choice=("Default length (10)" if int(g["flag"]) else opt["text"] if opt else "Body selector "+str(v)),parameter_hex=d[p_dest:p_dest+n].hex(),stock_preset_count=inf.get("preset_count",""),candidate_files=inf.get("candidate_files","")))
        for i,mid in enumerate(packed):
            if mid in moves and mid not in (0,65535):
                moves_out.append(dict(name=r["name"],donor=roster[r["moveset_row"]]["wrestler"],field=i,move_id=mid,move=moves[mid]["name"],linked_id=moves[mid]["linked_id"]))
    # Separate packs of four male templates, plus female templates in the last pack.
    male=[r for r in recipes if r["gender"]=="male"];female=[r for r in recipes if r["gender"]=="female"]
    for i in range(0,len(male),4):
        items=list(zip(male[i:i+4],TEMPLATES["male"]))
        if i+4>=len(male):items.extend(zip(female,TEMPLATES["female"]))
        emit(f"pack_{i//4+1:02d}",items,"packs")
    if not male and female:emit("pack_01",list(zip(female,TEMPLATES["female"])),"packs")
    for fn,rows in (("menu_combinations.csv",menu),("moveset_combinations.csv",moves_out)):
        with (a.out/fn).open("w",newline="",encoding="utf-8") as f:
            w=csv.DictWriter(f,fieldnames=rows[0].keys());w.writeheader();w.writerows(rows)
    (a.out/"manifest.json").write_text(json.dumps({"status":"STRUCTURALLY VERIFIED; IN-GAME UNTESTED","base_sha256":sha(base),"recipes":len(recipes),"files":manifest},indent=2)+"\n")
    print(f"Generated {len(recipes)} individual saves; {len(manifest)-len(recipes)} combined packs; {len(manifest)*2} SAV/MCD files")
if __name__=="__main__":main()

"""Export the existing reverse-engineered V3O OBJ and packet JSON, not replacement geometry."""
import argparse,json,struct
from pathlib import Path
def export(obj,packets,out,head_only=False,groups_out=None,embed_groups=False):
    vertices=[tuple(map(float,line.split()[1:4])) for line in Path(obj).read_text().splitlines() if line.startswith("v ")]
    records=json.loads(Path(packets).read_text())
    selected=[r for r in records if not head_only or all(g==0 for g in r["groups"])]
    groups=[]
    if groups_out is not None or embed_groups:
        for r in selected:
            ids=r["indices"]; gs=r["groups"]
            if len(gs)!=len(ids) or any(type(g) is not int or not 0<=g<27 for g in gs):
                raise ValueError("Invalid per-corner skeletal groups")
            groups.extend(gs)
    with Path(out).open("wb") as f:
        f.write(struct.pack("<4sI",b"WCGM" if embed_groups else b"WCM1",len(selected)))
        for r in selected:
            ids=r["indices"]; uv=r["uv"]; rgb=r["rgb"]; page=r["tpage"]; clut=r["clut"]
            if len(ids) not in (3,4) or len(ids)!=len(uv) or len(ids)!=len(rgb) or page not in (0xb8,0xb9):
                raise ValueError("Unsupported candidate packet")
            f.write(struct.pack("<I",len(ids)))
            for corner,(i,(u,v),c) in enumerate(zip(ids,uv,rgb)):
                if not 0<=i<len(vertices): raise ValueError("Vertex index")
                x=u+(128 if page==0xb9 else 0)
                if not (0<=x<256 and 0<=v<256): raise ValueError("Atlas coordinate")
                f.write(struct.pack("<5f4B2H",*vertices[i],(x+.5)/256,(v+.5)/256,*c,255,page,clut))
                if embed_groups: f.write(bytes([r["groups"][corner]]))
    if groups_out is not None:
        Path(groups_out).write_bytes(struct.pack("<4sI",b"WCG1",len(groups))+bytes(groups))
    print(f"Exported {len(selected)} original candidate polygons")
if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("obj");p.add_argument("packets");p.add_argument("out");p.add_argument("--head-only",action="store_true")
    p.add_argument("--groups-out",help="Optional WCG1 per-corner skeletal group sidecar")
    p.add_argument("--embed-groups",action="store_true",help="Embed original groups in WCGM mesh")
    a=p.parse_args();export(a.obj,a.packets,a.out,a.head_only,a.groups_out,a.embed_groups)

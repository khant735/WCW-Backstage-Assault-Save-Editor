"""Convert viewer triangles to the existing Vulkan WCM1 protocol.
Reject unsupported inputs rather than silently degrading materials.
"""
import math
import struct
from PIL import Image

def export_mesh(triangles, mesh_path, atlas_path, repeat=False, lines=False):
    # Each triangle is (three (x,y,z,u,v) vertices, PIL RGBA texture or None).
    triangles=list(triangles)
    corners=2 if lines else 3
    if not 0<len(triangles)<=1000000:
        raise ValueError('Unsupported triangle count')
    # Choose the smallest supported square atlas that fits all padded textures.
    sizes={id(t):t.size if t is not None else (1,1) for _,t in triangles}
    ordered=sorted(sizes,key=lambda k:(sizes[k][1],sizes[k][0]),reverse=True)
    def fits(side):
        x=y=row=0
        for k in ordered:
            w,h=sizes[k];w+=2;h+=2
            if w>side or h>side:return False
            if x+w>side:x=0;y+=row;row=0
            if y+h>side:return False
            x+=w;row=max(row,h)
        return True
    side=next((n for n in (256,512,1024,2048,4096,8192) if fits(n)),None)
    if side is None:raise ValueError('Textures exceed Vulkan atlas capacity')
    atlas=Image.new('RGBA',(side,side))
    slots={}
    x=y=row=0
    def slot(texture):
        nonlocal x,y,row
        key=id(texture)
        if key in slots:return slots[key]
        tex=texture.convert('RGBA') if texture is not None else Image.new('RGBA',(1,1),(133,151,168,255))
        w,h=tex.size
        if w+2>side or h+2>side:
            raise ValueError('Texture exceeds current Vulkan atlas capacity')
        if tex.getchannel('A').histogram()[1:255]!=[0]*254:
            raise ValueError('Partial transparency requires CPU renderer')
        if x+w+2>side:x=0;y+=row;row=0
        if y+h+2>side:raise ValueError('Textures exceed current Vulkan atlas capacity')
        atlas.paste(tex,(x+1,y+1))
        atlas.paste(tex.crop((0,0,w,1)),(x+1,y))
        atlas.paste(tex.crop((0,h-1,w,h)),(x+1,y+h+1))
        atlas.paste(tex.crop((0,0,1,h)),(x,y+1))
        atlas.paste(tex.crop((w-1,0,w,h)),(x+w+1,y+1))
        for dx,dy,sx,sy in ((0,0,0,0),(w+1,0,w-1,0),(0,h+1,0,h-1),(w+1,h+1,w-1,h-1)):
            atlas.putpixel((x+dx,y+dy),tex.getpixel((sx,sy)))
        result=(x+1,y+1,w,h)
        slots[key]=result
        x+=w+2;row=max(row,h+2)
        return result
    textures={id(t):t for _,t in triangles}
    for k in ordered:slot(textures[k])
    payload=bytearray(struct.pack('<4sI',b'WCL2' if lines else b'WCM2',len(triangles)))
    for vertices,texture in triangles:
        if len(vertices)!=corners:raise ValueError('Unexpected primitive corner count')
        ax,ay,w,h=slot(texture)
        payload.extend(struct.pack('<I',corners))
        for vertex in vertices:
            px,py,pz,u,v=vertex[:5]
            rgba=tuple(vertex[5:]) if len(vertex)==9 else (128,128,128,255)
            if len(vertex) not in (5,9) or any(not isinstance(c,int) or not 0<=c<=255 for c in rgba):
                raise ValueError('Invalid vertex modulation')
            if rgba[3]!=255:raise ValueError('Partial vertex transparency requires CPU renderer')
            if not all(math.isfinite(q) for q in (px,py,pz,u,v)):
                raise ValueError('Nonfinite vertex')
            if texture is None:u=v=.5
            payload.extend(struct.pack('<5f4B2H4fI',px,py,pz,u,1-v,*rgba,0,0,ax/side,ay/side,w/side,h/side,2 if repeat else 1))
    with open(mesh_path,'wb') as f:f.write(payload)
    with open(atlas_path,'wb') as f:f.write(atlas.tobytes())


def export_lines(segments, mesh_path, atlas_path):
    """Export pairs of XYZ/UV vertices and their solid colour textures."""
    export_mesh(segments, mesh_path, atlas_path, lines=True)

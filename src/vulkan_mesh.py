"""Convert viewer triangles to the existing Vulkan WCM1 protocol.
Reject unsupported inputs rather than silently degrading materials.
"""
import math
import struct
from PIL import Image

def export_mesh(triangles, mesh_path, atlas_path):
    # Each triangle is (three (x,y,z,u,v) vertices, PIL RGBA texture or None).
    triangles=list(triangles)
    if not 0<len(triangles)<=1000000:
        raise ValueError('Unsupported triangle count')
    atlas=Image.new('RGBA',(256,256))
    slots={}
    x=y=row=0
    def slot(texture):
        nonlocal x,y,row
        key=id(texture)
        if key in slots:return slots[key]
        tex=texture.convert('RGBA') if texture is not None else Image.new('RGBA',(1,1),(133,151,168,255))
        w,h=tex.size
        if w+2>256 or h+2>256:
            raise ValueError('Texture exceeds current Vulkan atlas capacity')
        if tex.getchannel('A').histogram()[1:255]!=[0]*254:
            raise ValueError('Partial transparency requires CPU renderer')
        if x+w+2>256:x=0;y+=row;row=0
        if y+h+2>256:raise ValueError('Textures exceed current Vulkan atlas capacity')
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
    payload=bytearray(struct.pack('<4sI',b'WCM1',len(triangles)))
    for vertices,texture in triangles:
        if len(vertices)!=3:raise ValueError('Expected triangle')
        ax,ay,w,h=slot(texture)
        payload.extend(struct.pack('<I',3))
        for px,py,pz,u,v in vertices:
            if not all(math.isfinite(q) for q in (px,py,pz,u,v)):
                raise ValueError('Nonfinite vertex')
            if texture is None:u=v=.5
            if not (0<=u<=1 and 0<=v<=1):
                raise ValueError('Repeating UV requires CPU renderer')
            au=(ax+.5+u*(w-1))/256
            av=(ay+.5+(1-v)*(h-1))/256
            payload.extend(struct.pack('<5f4B2H',px,py,pz,au,av,128,128,128,255,0,0))
    with open(mesh_path,'wb') as f:f.write(payload)
    with open(atlas_path,'wb') as f:f.write(atlas.tobytes())

"""Synthetic texture filter regression. No game data required.

Run with --cpu-only for the numerical reference, or with the packaged DLL
path to compare real Vulkan frame readback to the reference on a GPU.
"""
import argparse
import ctypes as ct
import math
import os
from pathlib import Path
import struct
import tempfile

SIDE = 256
W = H = 96
TX, TY, TW, TH = 7, 11, 4, 4
# Entire neighbouring atlas is magenta. No magenta may leak into this tile.
PIXELS = [[(35 + 28*x + 10*y, 20 + 18*x*x + 7*y, 64 + 6*x + 20*y, 255)
           for x in range(TW)] for y in range(TH)]
PIXELS[1][1] = (255, 0, 255, 0)  # transparent cutout with hostile RGB

def weights(t):
    return (-.5*t+t*t-.5*t*t*t, 1-2.5*t*t+1.5*t*t*t,
            .5*t+2*t*t-1.5*t*t*t, -.5*t*t+.5*t*t*t)

def clamp(v, lo, hi):
    return max(lo, min(hi, v))

def reference(u, v, mode):
    x, y = clamp(u*TW-.5, 0, TW-1), clamp(v*TH-.5, 0, TH-1)
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x-ix, y-iy
    def tap(i, j):
        return PIXELS[clamp(j, 0, TH-1)][clamp(i, 0, TW-1)]
    near = tap(math.floor(x+.5), math.floor(y+.5))
    if near[3] == 0:
        return (0, 0, 0, 0)  # OffscreenTarget transparent black clear
    if mode == 0:
        return near
    wx, wy = ((1-fx, fx), (1-fy, fy)) if mode == 1 else (weights(fx), weights(fy))
    shift = 0 if mode == 1 else -1
    out = [0.0]*4
    for j, b in enumerate(wy):
        for i, a in enumerate(wx):
            p = tap(ix+i+shift, iy+j+shift)
            for k in range(3):
                out[k] += p[k]*p[3]/255*a*b
            out[3] += p[3]/255*a*b
    rgb = near[:3] if out[3] <= .00001 else tuple(round(clamp(c/out[3], 0, 255)) for c in out[:3])
    return (*rgb, near[3])

def fixture(folder):
    atlas = bytearray(bytes((255,0,255,255))*(SIDE*SIDE))
    for y, row in enumerate(PIXELS):
        for x, p in enumerate(row):
            at = ((TY+y)*SIDE+TX+x)*4
            atlas[at:at+4] = bytes(p)
    # Full viewport quad, affine UVs, white PS1 modulation = 128.
    # Use two explicit triangles so animated vertex updates retain six vertices.
    corners = [(-1,-1,0,0,0), (1,-1,0,1,0), (-1,1,0,0,1), (1,1,0,1,1)]
    order = (0,1,2,2,1,3)
    mesh = bytearray(b"WCM2"+struct.pack("<I", 2))
    for tri in (order[:3], order[3:]):
        mesh.extend(struct.pack("<I", 3))
        for i in tri:
            mesh.extend(struct.pack("<5f4B2H4fI", *corners[i], 128,128,128,255, 0,0,
                                    TX/SIDE, TY/SIDE, TW/SIDE, TH/SIDE, 1))
    mesh_path, atlas_path = folder/"mesh.wcm", folder/"atlas.rgba"
    mesh_path.write_bytes(mesh); atlas_path.write_bytes(atlas)
    return mesh_path, atlas_path, [p for i in order for p in corners[i][:3]]

def expected(mode):
    return bytes(c for y in range(H) for x in range(W)
                 for c in reference((x+.5)/W, (y+.5)/H, mode))

def cpu_checks():
    assert all(abs(sum(weights(t))-1) < 1e-12 for t in (0,.125,.25,.5,.75,.999))
    assert weights(0) == (0,1,0,0)
    assert abs(sum(a*b for a,b in zip(weights(.25),(0,.2,.8,1)))-.33125)<1e-12
    frames = [expected(i) for i in range(3)]
    assert len(set(frames)) == 3
    for y in range(H):
        for x in range(W):
            i=(y*W+x)*4
            if frames[0][i:i+4] == bytes((0,0,0,0)):
                assert frames[1][i:i+4] == frames[2][i:i+4] == frames[0][i:i+4]
    for mode in range(3):
        assert reference(0,0,mode)==PIXELS[0][0]
        assert reference(1,1,mode)==PIXELS[-1][-1]
    print("CPU reference: 3 distinct modes; cubic weights; atlas edge and cutout checks passed")

def gpu_checks(dll_path):
    # DLL uses cdecl. Keep dependency search directory alive for Windows.
    dll_path = dll_path.resolve()
    if os.name == "nt":
        dep = os.add_dll_directory(str(dll_path.parent))
    lib = ct.CDLL(str(dll_path))
    lib.wcw_vk_error.restype = ct.c_char_p
    lib.wcw_vk_destroy.argtypes = [ct.c_void_p]
    lib.wcw_vk_destroy.restype = None
    lib.wcw_vk_render.argtypes = [ct.c_void_p,ct.POINTER(ct.c_float),ct.c_int,ct.POINTER(ct.c_uint8),ct.c_size_t]
    lib.wcw_vk_render.restype = ct.c_int
    lib.wcw_vk_set_texture_filter.argtypes = [ct.c_void_p,ct.c_uint]
    lib.wcw_vk_set_texture_filter.restype = ct.c_int
    lib.wcw_vk_update_positions.argtypes = [ct.c_void_p,ct.POINTER(ct.c_float),ct.c_size_t]
    lib.wcw_vk_update_positions.restype = ct.c_int
    for name in ("wcw_vk_create","wcw_vk_create_animated"):
        create = getattr(lib,name)
        create.argtypes = [ct.c_char_p,ct.c_char_p,ct.c_char_p,ct.c_uint,ct.c_uint,ct.c_int]
        create.restype = ct.c_void_p
        with tempfile.TemporaryDirectory() as tmp:
            mesh,atlas,xyz = fixture(Path(tmp))
            session = create(str(mesh).encode("utf-8"),str(atlas).encode("utf-8"),
                             str(dll_path.parent/"shaders").encode("utf-8"),W,H,0)
            if not session:
                raise RuntimeError(lib.wcw_vk_error().decode())
            try:
                matrix=(ct.c_float*16)(1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
                buffer=(ct.c_uint8*(W*H*4))()
                first=None
                for mode in (0,1,2,0):
                    assert lib.wcw_vk_set_texture_filter(session,mode),lib.wcw_vk_error()
                    if name.endswith("animated"):
                        assert lib.wcw_vk_update_positions(session,(ct.c_float*len(xyz))(*xyz),len(xyz)//3)
                    assert lib.wcw_vk_render(session,matrix,0,buffer,len(buffer)),lib.wcw_vk_error()
                    actual=bytes(buffer); want=expected(mode)
                    max_err=max(abs(a-b) for a,b in zip(actual,want))
                    assert max_err<=2, f"{name}: mode {mode}, maximum channel error {max_err}"
                    if mode==0:
                        if first is None:first=actual
                        else:assert first==actual,"Nearest frame changed after returning to mode zero"
                # Picking must ignore filter changes.
                assert lib.wcw_vk_render(session,matrix,1,buffer,len(buffer))
                pick=bytes(buffer)
                assert lib.wcw_vk_set_texture_filter(session,2)
                assert lib.wcw_vk_render(session,matrix,1,buffer,len(buffer))
                assert bytes(buffer)==pick
                assert not lib.wcw_vk_set_texture_filter(session,3)
                print(f"{name}: 3 GPU sampling modes, live switching and stable picking passed")
            finally:
                lib.wcw_vk_destroy(session)
    if os.name=="nt":
        dep.close()

if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dll",type=Path,nargs="?")
    parser.add_argument("--cpu-only",action="store_true")
    args=parser.parse_args()
    cpu_checks()
    if not args.cpu_only:
        if not args.dll:parser.error("provide DLL path or --cpu-only")
        gpu_checks(args.dll)

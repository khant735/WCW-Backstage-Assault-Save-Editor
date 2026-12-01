import ctypes as C
import atexit
import time
import statistics
from pathlib import Path

class Vertex(C.Structure):
    _fields_ = [(n,C.c_float) for n in ('x','y','z','u','v')]

class Triangle(C.Structure):
    _fields_ = [('a',Vertex),('b',Vertex),('c',Vertex),
                ('texture',C.POINTER(C.c_uint8))] + [(n,C.c_int) for n in ('tw','th','face','wrap')]

dll=C.CDLL(str(Path('wcw_raster.dll').resolve()))
if hasattr(dll,'wcw_raster_shutdown'):
    dll.wcw_raster_shutdown.argtypes=[]
    dll.wcw_raster_shutdown.restype=None
    atexit.register(dll.wcw_raster_shutdown)
draw=dll.wcw_raster
draw.argtypes=[C.c_int,C.c_int,C.POINTER(C.c_uint8),C.POINTER(C.c_float),
               C.POINTER(C.c_int32),C.POINTER(Triangle),C.c_int,C.c_int]
draw.restype=C.c_int
w,h=640,480
n=w*h
texture=(C.c_uint8*4)(255,0,0,255)
triangles=(Triangle*2)(
    Triangle(Vertex(0,0,0,0,0),Vertex(w,0,0,1,0),Vertex(0,h,0,0,1),texture,1,1,7,0),
    Triangle(Vertex(0,0,1,0,0),Vertex(w/2,0,1,1,0),Vertex(0,h/2,1,0,1),None,0,0,8,0))
dll.wcw_raster_capabilities.argtypes=[]
dll.wcw_raster_capabilities.restype=C.c_int
dll.wcw_raster_set_mode.argtypes=[C.c_int]
dll.wcw_raster_set_mode.restype=C.c_int
caps=dll.wcw_raster_capabilities()
reference=None
rgba=(C.c_uint8*(n*4))()
depth=(C.c_float*n)()
picking=(C.c_int32*n)()
reset=bytes(C.c_float(float('-inf')))*n
for mode,name in ((1,'Scalar'),(2,'SSE'),(4,'AVX2')):
    if not caps&mode:
        print(f'SKIP: {name} unsupported')
        continue
    assert dll.wcw_raster_set_mode(mode)==0
    for workers in (1,2,4,8,4,1,8):
        times=[]
        for _ in range(6):
            C.memset(rgba,0,n*4)
            C.memmove(depth,reset,n*4)
            C.memset(picking,255,n*4)
            start=time.perf_counter()
            assert draw(w,h,rgba,depth,picking,triangles,len(triangles),workers)==0
            times.append(time.perf_counter()-start)
            assert picking[10*w+10]==8
            assert picking[10*w+400]==7
            assert picking[-1]==-1
            assert tuple(rgba[4*(10*w+400):4*(10*w+400)+4])==(255,0,0,255)
            result=(bytes(rgba),bytes(depth),bytes(picking))
            if reference is None: reference=result
            assert result==reference, f'Output differs: {name}, {workers} workers'
        ms=statistics.median(times[1:])*1000
        print(f'{name} {workers} workers: {ms:.3f} ms, {1000/ms:.1f} raster calls/s')
assert dll.wcw_raster_set_mode(0)==0
print('PASS: deterministic colour, depth and picking')

if hasattr(dll,'wcw_raster_shutdown'):
    dll.wcw_raster_shutdown()
    C.memset(rgba,0,n*4)
    C.memmove(depth,reset,n*4)
    C.memset(picking,255,n*4)
    assert draw(w,h,rgba,depth,picking,triangles,len(triangles),4)==0
    assert (bytes(rgba),bytes(depth),bytes(picking))==reference
    dll.wcw_raster_shutdown()
    print('PASS: worker shutdown and restart')

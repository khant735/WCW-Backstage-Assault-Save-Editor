"""Native Vulkan renderer transport, compatible with VulkanSession."""
import ctypes as C
import os
import math
import time
from pathlib import Path

class VulkanDLLSession:
    def __init__(self, executable, mesh, atlas, width=512, height=512, filtering='nearest', window=None, vsync=True, frames=2):
        self.handle = None
        self.direct = window is not None
        self.size = (int(width), int(height))
        self.last_timing = {}
        dll = Path(executable).resolve()
        self.shaders = dll.parent/'shaders'
        self.directory = os.add_dll_directory(str(dll.parent)) if hasattr(os,'add_dll_directory') else None
        try:
            self.lib = C.CDLL(str(dll))
            signatures = {
                'wcw_vk_abi': (C.c_uint, []),
                'wcw_vk_error': (C.c_char_p, []),
                'wcw_vk_create': (C.c_void_p, [C.c_char_p,C.c_char_p,C.c_char_p,C.c_uint32,C.c_uint32,C.c_int]),
                'wcw_vk_device': (C.c_char_p,[C.c_void_p]),
                'wcw_vk_render': (C.c_int,[C.c_void_p,C.POINTER(C.c_float),C.c_int,C.POINTER(C.c_uint8),C.c_size_t]),
                'wcw_vk_destroy': (None,[C.c_void_p]),
            }
            if self.direct:
                signatures['wcw_vk_create_direct']=(C.c_void_p,signatures['wcw_vk_create'][1]+[C.c_void_p])
                signatures['wcw_vk_create_direct_mode']=(C.c_void_p,signatures['wcw_vk_create_direct'][1]+[C.c_int])
                signatures['wcw_vk_present']=(C.c_int,[C.c_void_p,C.POINTER(C.c_float)])
            for name,(restype,args) in signatures.items():
                fn=getattr(self.lib,name);fn.restype=restype;fn.argtypes=args
            if self.lib.wcw_vk_abi()!=1:raise RuntimeError('Unsupported Vulkan DLL ABI')
            if filtering not in ('nearest','linear'):raise ValueError('Invalid filter')
            args=(os.fsencode(mesh),os.fsencode(atlas),os.fsencode(dll.parent/'shaders'),*self.size,int(filtering=='linear'))
            if self.direct:
                if frames not in (1,2,3):raise ValueError('Invalid frames in flight')
                buffered=getattr(self.lib,'wcw_vk_create_direct_buffered',None)
                if buffered is None:raise RuntimeError('Vulkan DLL requires update for selectable buffering')
                buffered.restype=C.c_void_p
                buffered.argtypes=signatures['wcw_vk_create_direct_mode'][1]+[C.c_uint32]
                self.handle=buffered(*args,window,int(vsync),frames)
            else:
                self.handle=self.lib.wcw_vk_create(*args)
            if not self.handle:raise RuntimeError(self.error())
            self.gpu=self.lib.wcw_vk_device(self.handle).decode('utf-8','replace') + (' (Direct)' if self.direct else ' (DLL)')
            self.buffer=None if self.direct else (C.c_uint8*(self.size[0]*self.size[1]*4))()
        except BaseException:
            self.close()
            raise
    def attach_lines(self, mesh, atlas):
        if not self.direct or not self.handle:
            raise RuntimeError('Native lines require an open direct session')
        fn=getattr(self.lib,'wcw_vk_attach_lines',None)
        if fn is None:
            raise RuntimeError('Vulkan DLL does not support native line overlays')
        fn.restype=C.c_int
        fn.argtypes=[C.c_void_p,C.c_char_p,C.c_char_p,C.c_char_p]
        if not fn(self.handle,os.fsencode(mesh),os.fsencode(atlas),os.fsencode(self.shaders)):
            raise RuntimeError(self.error())
    def error(self):
        return (self.lib.wcw_vk_error() or b'Unknown Vulkan DLL error').decode('utf-8','replace')
    def render(self,matrix,picking=False):
        values=tuple(float(v) for v in matrix)
        if len(values)!=16 or not all(math.isfinite(v) for v in values):raise ValueError('Invalid camera matrix')
        if not self.handle:raise RuntimeError('Vulkan DLL session closed')
        start=time.perf_counter()
        if self.direct:
            if picking:raise RuntimeError('Picking unavailable in direct mode')
            if not self.lib.wcw_vk_present(self.handle,(C.c_float*16)(*values)):raise RuntimeError(self.error())
            self.last_timing={'roundtrip_ms':(time.perf_counter()-start)*1000}
            return (*self.size,None)
        if not self.lib.wcw_vk_render(self.handle,(C.c_float*16)(*values),int(picking),self.buffer,len(self.buffer)):raise RuntimeError(self.error())
        pixels=bytes(self.buffer)
        self.last_timing={'roundtrip_ms':(time.perf_counter()-start)*1000}
        return (*self.size,pixels)
    def close(self):
        if self.handle:
            self.lib.wcw_vk_destroy(self.handle)
            self.handle=None
        if self.directory is not None:
            self.directory.close()
            self.directory=None

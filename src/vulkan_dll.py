"""Native Vulkan renderer transport, compatible with VulkanSession."""
import ctypes as C
import os
import math
import time
from pathlib import Path

class VulkanDLLSession:
    def __init__(self, executable, mesh, atlas, width=512, height=512, filtering='nearest'):
        self.handle = None
        self.size = (int(width), int(height))
        self.last_timing = {}
        dll = Path(executable).resolve()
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
            for name,(restype,args) in signatures.items():
                fn=getattr(self.lib,name);fn.restype=restype;fn.argtypes=args
            if self.lib.wcw_vk_abi()!=1:raise RuntimeError('Unsupported Vulkan DLL ABI')
            if filtering not in ('nearest','linear'):raise ValueError('Invalid filter')
            self.handle=self.lib.wcw_vk_create(os.fsencode(mesh),os.fsencode(atlas),os.fsencode(dll.parent/'shaders'),*self.size,int(filtering=='linear'))
            if not self.handle:raise RuntimeError(self.error())
            self.gpu=self.lib.wcw_vk_device(self.handle).decode('utf-8','replace')+' (DLL)'
            self.buffer=(C.c_uint8*(self.size[0]*self.size[1]*4))()
        except BaseException:
            self.close()
            raise
    def error(self):
        return (self.lib.wcw_vk_error() or b'Unknown Vulkan DLL error').decode('utf-8','replace')
    def render(self,matrix,picking=False):
        values=tuple(float(v) for v in matrix)
        if len(values)!=16 or not all(math.isfinite(v) for v in values):raise ValueError('Invalid camera matrix')
        if not self.handle:raise RuntimeError('Vulkan DLL session closed')
        start=time.perf_counter()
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

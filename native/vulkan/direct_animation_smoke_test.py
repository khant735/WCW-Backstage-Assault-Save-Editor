"""Windows-only Direct Vulkan CAT-vertex smoke test using synthetic data.

Run with the packaged WCWVulkanRenderer.dll path on a Windows Vulkan GPU.
--exports-only checks the packaged public ABI without requiring a GPU.
No game assets, Python dependencies or image readback are needed.
"""
import argparse
import ctypes as ct
import math
import os
from pathlib import Path
import tempfile
from filter_smoke_test import fixture, W, H

def bind(lib, name, result, args):
    fn = getattr(lib, name)
    fn.restype, fn.argtypes = result, args
    return fn

def load_exports(path):
    lib = ct.CDLL(str(path))
    assert bind(lib, "wcw_vk_abi", ct.c_uint, [])() == 1
    bind(lib, "wcw_vk_error", ct.c_char_p, [])
    bind(lib, "wcw_vk_destroy", None, [ct.c_void_p])
    bind(lib, "wcw_vk_present", ct.c_int, [ct.c_void_p, ct.POINTER(ct.c_float)])
    bind(lib, "wcw_vk_update_positions", ct.c_int, [ct.c_void_p, ct.POINTER(ct.c_float), ct.c_size_t])
    bind(lib, "wcw_vk_set_texture_filter", ct.c_int, [ct.c_void_p, ct.c_uint])
    bind(lib, "wcw_vk_render", ct.c_int, [ct.c_void_p, ct.POINTER(ct.c_float), ct.c_int, ct.POINTER(ct.c_uint8), ct.c_size_t])
    for name in ("wcw_vk_create_direct_buffered", "wcw_vk_create_direct_animated_buffered"):
        bind(lib, name, ct.c_void_p, [ct.c_char_p]*3 + [ct.c_uint,ct.c_uint,ct.c_int,ct.c_void_p,ct.c_int,ct.c_uint])
    for name in ("wcw_vk_create", "wcw_vk_create_animated"):
        bind(lib, name, ct.c_void_p, [ct.c_char_p]*3+[ct.c_uint,ct.c_uint,ct.c_int])
    print("ABI 1: static and animated creation, presentation, readback, position update and filtering exports found")
    return lib

def gpu_smoke(lib, path):
    if os.name != "nt":
        raise RuntimeError("Direct presentation smoke requires a Windows Vulkan GPU")
    from ctypes import wintypes as wt
    user = ct.WinDLL("user32", use_last_error=True)
    kernel = ct.WinDLL("kernel32", use_last_error=True)
    # Use an ordinary visible Win32 window, as the editor does.
    wndproc = ct.WINFUNCTYPE(ct.c_ssize_t, wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM)
    default = bind(user,"DefWindowProcW",ct.c_ssize_t,[wt.HWND,wt.UINT,wt.WPARAM,wt.LPARAM])
    proc = ct.cast(default,wndproc)
    class WNDCLASS(ct.Structure):
        _fields_ = [("style",wt.UINT),("lpfnWndProc",wndproc),("cbClsExtra",ct.c_int),
                    ("cbWndExtra",ct.c_int),("hInstance",wt.HINSTANCE),("hIcon",wt.HICON),
                    ("hCursor",wt.HANDLE),("hbrBackground",wt.HBRUSH),("lpszMenuName",wt.LPCWSTR),
                    ("lpszClassName",wt.LPCWSTR)]
    instance=bind(kernel,"GetModuleHandleW",wt.HMODULE,[wt.LPCWSTR])(None)
    classname=f"WCWDirectAnimationSmoke{os.getpid()}"
    cls=WNDCLASS(0,proc,0,0,instance,None,None,None,None,classname)
    register=bind(user,"RegisterClassW",wt.ATOM,[ct.POINTER(WNDCLASS)])
    if not register(ct.byref(cls)):raise ct.WinError(ct.get_last_error())
    unregister=bind(user,"UnregisterClassW",wt.BOOL,[wt.LPCWSTR,wt.HINSTANCE])
    create_window=bind(user,"CreateWindowExW",wt.HWND,[wt.DWORD,wt.LPCWSTR,wt.LPCWSTR,wt.DWORD,
                           ct.c_int,ct.c_int,ct.c_int,ct.c_int,wt.HWND,wt.HMENU,wt.HINSTANCE,ct.c_void_p])
    destroy_window=bind(user,"DestroyWindow",wt.BOOL,[wt.HWND])
    is_window=bind(user,"IsWindow",wt.BOOL,[wt.HWND])
    peek=bind(user,"PeekMessageW",wt.BOOL,[ct.POINTER(wt.MSG),wt.HWND,wt.UINT,wt.UINT,wt.UINT])
    translate=bind(user,"TranslateMessage",wt.BOOL,[ct.POINTER(wt.MSG)])
    dispatch=bind(user,"DispatchMessageW",ct.c_ssize_t,[ct.POINTER(wt.MSG)])
    title=bind(user,"SetWindowTextW",wt.BOOL,[wt.HWND,wt.LPCWSTR])
    def pump(window):
        msg=wt.MSG()
        while peek(ct.byref(msg),None,0,0,1):
            if msg.message==0x12:raise RuntimeError("Window closed")
            translate(ct.byref(msg));dispatch(ct.byref(msg))
        if not is_window(window):raise RuntimeError("Window closed")
    def check(result):
        if not result:raise RuntimeError(lib.wcw_vk_error().decode(errors="replace"))
    window=None
    try:
        window=create_window(0,classname,"Direct animation smoke",0x10CF0000,100,100,400,400,None,None,instance,None)
        if not window:raise ct.WinError(ct.get_last_error())
        pump(window)
        with tempfile.TemporaryDirectory() as tmp:
            mesh,atlas,xyz=fixture(Path(tmp))
            args=[str(mesh).encode("utf-8"),str(atlas).encode("utf-8"),str(path.parent/"shaders").encode("utf-8"),W,H,0,window]
            matrix=(ct.c_float*16)(1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
            # Run all supported in-flight configurations with both present modes.
            for slots in (1,2,3):
                for vsync in (0,1):
                    title(window,f"Direct animation — {slots} slot(s), VSync {vsync}")
                    session=lib.wcw_vk_create_direct_animated_buffered(*args,vsync,slots)
                    check(session)
                    try:
                        check(lib.wcw_vk_present(session,matrix))
                        if lib.wcw_vk_update_positions(session,(ct.c_float*len(xyz))(*xyz),len(xyz)//3-1):
                            raise RuntimeError("Invalid count accepted")
                        for frame in range(60):
                            pump(window)
                            if frame%3==0:
                                shifted=[v*.65 + (.25*math.sin(frame*.15) if i%3==0 else 0) for i,v in enumerate(xyz)]
                                check(lib.wcw_vk_update_positions(session,(ct.c_float*len(shifted))(*shifted),len(shifted)//3))
                            if frame%20==0:check(lib.wcw_vk_set_texture_filter(session,frame//20))
                            check(lib.wcw_vk_present(session,matrix))
                        out=(ct.c_uint8*4)()
                        if lib.wcw_vk_render(session,matrix,0,out,len(out)):
                            raise RuntimeError("Direct session unexpectedly supports readback")
                        print(f"Direct animated: {slots} slot(s), VSync {vsync}, 60 presents passed")
                    finally:lib.wcw_vk_destroy(session)
    finally:
        if window and is_window(window):destroy_window(window)
        unregister(classname,instance)

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dll",type=Path)
    parser.add_argument("--exports-only",action="store_true")
    args=parser.parse_args()
    path=args.dll.resolve()
    dep=os.add_dll_directory(str(path.parent)) if os.name=="nt" else None
    try:
        lib=load_exports(path)
        if not args.exports_only:gpu_smoke(lib,path)
    finally:
        if dep:dep.close()

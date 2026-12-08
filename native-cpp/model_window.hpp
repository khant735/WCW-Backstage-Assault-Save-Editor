#pragma once
#include "model_session.hpp"
#include "vulkan_transport.hpp"
#include "vulkan_camera.hpp"
#include <commdlg.h>
#include <windowsx.h>
#include <memory>
namespace wcw {
struct ModelWindow {
    ModelSession model;
    std::unique_ptr<VulkanTransport> renderer;
    double yaw=.4,pitch=.15,zoom=1,roll=0,panx=0,pany=0;
    POINT last{};bool dragging=false;
    std::filesystem::path temp;
    std::vector<std::uint8_t> pixels;
    ~ModelWindow(){renderer.reset();if(!temp.empty()){std::error_code ec;std::filesystem::remove_all(temp,ec);}}
    void render(HWND w){if(!renderer)return;pixels=renderer->render(camera_matrix(model.mesh.vertices,yaw,pitch,zoom,panx,pany,roll,false,512,512));for(size_t i=0;i<pixels.size();i+=4)std::swap(pixels[i],pixels[i+2]);InvalidateRect(w,nullptr,FALSE);}
};
inline std::filesystem::path model_pick(HWND owner,const wchar_t* filter){
    wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=owner;d.lpstrFilter=filter;d.lpstrFile=path;d.nMaxFile=32768;d.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;return GetOpenFileNameW(&d)?std::filesystem::path(path):std::filesystem::path{};
}
inline void model_write(const std::filesystem::path& path,const void* data,size_t size){std::ofstream f(path,std::ios::binary);f.write(static_cast<const char*>(data),static_cast<std::streamsize>(size));if(!f)throw std::runtime_error("Cannot write renderer input");}
inline LRESULT CALLBACK model_window_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto* s=reinterpret_cast<ModelWindow*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    try{
        switch(msg){
        case WM_CREATE:{auto* cs=reinterpret_cast<CREATESTRUCTW*>(lp);SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));return 0;}
        case WM_LBUTTONDOWN:if(s){SetFocus(w);SetCapture(w);s->dragging=true;s->last={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};}return 0;
        case WM_LBUTTONUP:if(s){s->dragging=false;ReleaseCapture();}return 0;
        case WM_CAPTURECHANGED:if(s)s->dragging=false;return 0;
        case WM_MOUSEMOVE:if(s&&s->dragging){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};s->yaw+=(p.x-s->last.x)*.01;s->pitch+=(p.y-s->last.y)*.01;s->last=p;s->render(w);}return 0;
        case WM_MOUSEWHEEL:if(s){s->zoom=std::clamp(s->zoom*std::pow(1.1,GET_WHEEL_DELTA_WPARAM(wp)/120.0),.15,12.0);s->render(w);}return 0;
        case WM_KEYDOWN:if(s){switch(wp){case VK_LEFT:s->yaw-=.05;break;case VK_RIGHT:s->yaw+=.05;break;case VK_UP:s->pitch-=.05;break;case VK_DOWN:s->pitch+=.05;break;case 'A':s->roll-=3;break;case 'D':s->roll+=3;break;case 'W':s->pany-=5;break;case 'S':s->pany+=5;break;case 'R':s->yaw=.4;s->pitch=.15;s->roll=s->panx=s->pany=0;s->zoom=1;break;default:return DefWindowProcW(w,msg,wp,lp);}s->render(w);}return 0;
        case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));if(s&&!s->pixels.empty()){int side=std::min(r.right,r.bottom);BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=512;bi.bmiHeader.biHeight=-512;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;StretchDIBits(dc,(r.right-side)/2,(r.bottom-side)/2,side,side,0,0,512,512,s->pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);}EndPaint(w,&ps);return 0;}
        case WM_NCDESTROY:SetWindowLongPtrW(w,GWLP_USERDATA,0);return DefWindowProcW(w,msg,wp,lp);
        }
    }catch(const std::exception& e){MessageBoxA(w,e.what(),"Model preview error",MB_ICONERROR);return 0;}
    return DefWindowProcW(w,msg,wp,lp);
}
inline std::filesystem::path discover_model_renderer(){
    wchar_t exe[32768]{};auto n=GetModuleFileNameW(nullptr,exe,32768);if(!n||n>=32768)return {};
    auto root=std::filesystem::path(exe).parent_path();
    for(auto dir:{root/L"vulkan",root/L"resources"/L"vulkan",root}){
        auto dll=dir/L"WCWVulkanRenderer.dll";
        if(std::filesystem::is_regular_file(dll)&&std::filesystem::is_regular_file(dir/L"shaders"/L"mesh.vert.spv")&&std::filesystem::is_regular_file(dir/L"shaders"/L"mesh.frag.spv"))return dll;
    }return {};
}
inline void open_model_window(HWND owner){
    auto obj=model_pick(owner,L"Wavefront OBJ (*.obj)\0*.obj\0");if(obj.empty())return;
    auto dll=discover_model_renderer();if(dll.empty())dll=model_pick(owner,L"Vulkan renderer DLL (*.dll)\0*.dll\0");if(dll.empty())return;
    auto s=std::make_unique<ModelWindow>();s->model=load_model_session(obj);
    std::array<double,3> lo=s->model.mesh.vertices.front(),hi=lo;
    for(auto v:s->model.mesh.vertices)for(int i=0;i<3;++i){lo[i]=std::min(lo[i],v[i]);hi[i]=std::max(hi[i],v[i]);}
    double extent=std::max({hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2]});if(!std::isfinite(extent)||extent<=0)throw std::runtime_error("Invalid model extent");
    for(auto& v:s->model.mesh.vertices)for(int i=0;i<3;++i)v[i]=(v[i]-(lo[i]+hi[i])*.5)/extent;
    auto mesh=prepare_model(s->model);
    wchar_t dir[MAX_PATH]{},name[MAX_PATH]{};if(!GetTempPathW(MAX_PATH,dir)||!GetTempFileNameW(dir,L"wcw",0,name))throw std::runtime_error("Cannot allocate renderer directory");
    DeleteFileW(name);if(!CreateDirectoryW(name,nullptr))throw std::runtime_error("Cannot create renderer directory");s->temp=name;
    auto mp=s->temp/L"mesh.bin",ap=s->temp/L"atlas.rgba";model_write(mp,mesh.payload.data(),mesh.payload.size());model_write(ap,mesh.atlas.image.pixels.data(),mesh.atlas.image.pixels.size()*4);
    s->renderer=std::make_unique<VulkanTransport>(dll,mp,ap,512,512);
    WNDCLASSW c{};c.lpfnWndProc=model_window_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWNativeModelPreview";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&c);
    auto w=CreateWindowExW(0,c.lpszClassName,L"Native Vulkan model preview",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,800,700,owner,nullptr,c.hInstance,s.get());if(!w)throw std::runtime_error("Cannot create model window");
    struct WindowGuard{HWND w;~WindowGuard(){if(IsWindow(w))DestroyWindow(w);}} guard{w};
    s->render(w);ShowWindow(w,SW_SHOW);EnableWindow(owner,FALSE);
    MSG msg{};while(IsWindow(w)){auto result=GetMessageW(&msg,nullptr,0,0);if(result<=0){if(result==0)PostQuitMessage(static_cast<int>(msg.wParam));break;}TranslateMessage(&msg);DispatchMessageW(&msg);}
    EnableWindow(owner,TRUE);SetActiveWindow(owner);
}
}

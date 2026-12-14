#pragma once
#include "model_session.hpp"
#include "vulkan_transport.hpp"
#include "vulkan_camera.hpp"
#include "viewer_controls.hpp"
#include <commdlg.h>
#include <windowsx.h>
#include <memory>
#include <chrono>
namespace wcw {
enum class ViewerSettings : unsigned { Renderer, Vsync, Benchmark, Display };
struct ModelWindow {
    ModelSession model;
    std::unique_ptr<VulkanTransport> renderer;
    double yaw=.4,pitch=.15,zoom=1,roll=0,panx=0,pany=0;
    POINT last{};bool dragging=false;
    HWND panel{},filter_panel{}; std::array<HWND,7> sliders{},labels{};
    std::array<HWND,4> settings_panels{};
    std::wstring benchmark_result=L"Ready. Start a 10-second benchmark.";
    HWND settings_window(ViewerSettings kind)const{return settings_panels[static_cast<unsigned>(kind)];}
    void sync_settings_panels(){
        if(auto p=settings_window(ViewerSettings::Renderer)){
            CheckRadioButton(p,500,501,direct?501:500);
            auto status=direct_fallback_reason.empty()?std::wstring(L"Direct is the default for static models and CAT playback. Grid, axes, compass, radar and wireframe require off-screen mode."):L"Off-screen fallback: "+direct_fallback_reason;
            SetDlgItemTextW(p,502,status.c_str());
        }
        if(auto p=settings_window(ViewerSettings::Vsync)){
            CheckRadioButton(p,510,511,vsync?510:511);
        }
        if(auto p=settings_window(ViewerSettings::Benchmark)){
            EnableWindow(GetDlgItem(p,520),!benchmark&&bool(renderer));
            EnableWindow(GetDlgItem(p,521),benchmark);
            SetDlgItemTextW(p,522,benchmark_result.c_str());
        }
        if(auto p=settings_window(ViewerSettings::Display)){
            CheckRadioButton(p,530,531,fullscreen?531:530);
        }
    }
    TextureFilter filter=TextureFilter::Nearest;
    void sync_filter_panel(){if(filter_panel)CheckRadioButton(filter_panel,400,402,400+static_cast<int>(filter));}
    void set_filter(HWND w,TextureFilter requested){
        if(requested==filter)return;
        if(!renderer)throw std::runtime_error("Renderer is not ready");
        if(renderer->supports_live_filter()){
            renderer->set_texture_filter(requested);
            filter=requested;
            stop_benchmark(w,false);
        }else{
            if(requested==TextureFilter::Bicubic)throw std::runtime_error("Bicubic requires the updated Vulkan DLL and shaders");
            // Older renderer packages can still switch their two sampler modes.
            auto old=filter;filter=requested;
            try{rebuild(w);}
            catch(...){filter=old;rebuild(w);throw;}
        }
        last_title={};sync_filter_panel();render(w);
    }
    int value(int i) const {auto deg=[](double x){return int(std::round(std::fmod(std::fmod(x,360.)+360.,360.)));};switch(i){case 0:return int(posx);case 1:return int(posy);case 2:return int(posz);case 3:return deg(yaw*180/std::numbers::pi);case 4:return deg(pitch*180/std::numbers::pi);case 5:return deg(roll);default:return int(std::round(zoom*100));}}
    void set_value(int i,int v){if(i<3)v=std::clamp(v,-4096,4096);else if(i<6)v=std::clamp(v,0,360);else v=std::clamp(v,15,1200);switch(i){case 0:posx=v;break;case 1:posy=v;break;case 2:posz=v;break;case 3:yaw=v*std::numbers::pi/180;break;case 4:pitch=v*std::numbers::pi/180;break;case 5:roll=v;break;case 6:zoom=v/100.;break;}}
    void sync_panel(){if(!panel)return;const wchar_t* names[]={L"X",L"Y",L"Z",L"Yaw",L"Pitch",L"Roll",L"Zoom"};for(int i=0;i<7;++i){SetScrollPos(sliders[i],SB_CTL,value(i),TRUE);auto t=std::wstring(names[i])+L": "+(i==6?std::to_wstring(zoom).substr(0,4):std::to_wstring(value(i)));SetWindowTextW(labels[i],t.c_str());}}

    bool wire=false,grid=false,axes=false,compass=false,radar=false,textured=true;
    std::filesystem::path flat_mp,flat_ap;
    double posx=0,posy=0,posz=0;
    std::array<float,16> matrix() const {auto m=camera_matrix(camera_bounds.empty()?model.mesh.vertices:camera_bounds,yaw,pitch,zoom,panx,pany,roll,false,width,height);m[12]+=float((m[0]*posx+m[4]*posy+m[8]*posz)/4096);m[13]+=float((m[1]*posx+m[5]*posy+m[9]*posz)/4096);return m;}
    bool direct=true,vsync=true,fullscreen=false,resize_pending=false; std::wstring direct_fallback_reason; unsigned width=512,height=512; WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)}; LONG_PTR old_style{};
    std::filesystem::path dll,mp,ap;
    using Clock=std::chrono::steady_clock;
    bool benchmark=false; Clock::time_point started{},previous{},last_title{};
    bool playing=false,pose_dirty=true;
    Clock::time_point animation_start{};
    uint32_t paused_tick=0,last_tick=0;
    std::array<double,3> animation_center{};
    double animation_extent=1;
    std::vector<size_t> animation_corners;
    std::vector<std::array<double,3>> camera_bounds;
    uint32_t animation_tick()const{
        if(!playing)return paused_tick;
        auto elapsed=std::chrono::duration<double>(Clock::now()-animation_start).count();
        return uint32_t((uint64_t(elapsed*65536.)+paused_tick)%model.animation_ticks);
    }
    void update_pose(){
        if(!model.pose_vertices)return;
        auto tick=(animation_tick()/2184)*2184;if(!pose_dirty&&tick==last_tick)return;
        auto vertices=model.pose_vertices(tick);
        if(vertices.size()!=model.mesh.vertices.size())throw std::runtime_error("CAT pose vertex count mismatch");
        for(auto& v:vertices)for(unsigned i=0;i<3;++i)v[i]=(v[i]-animation_center[i])/animation_extent;
        std::vector<float> xyz;xyz.reserve(animation_corners.size()*3);
        for(auto i:animation_corners)for(auto v:vertices.at(i))xyz.push_back(float(v));
        renderer->update_positions(xyz);
        model.mesh.vertices=std::move(vertices);last_tick=tick;pose_dirty=false;
    }
    void toggle_animation(HWND w){
        if(!model.pose_vertices)return;
        if(playing){paused_tick=animation_tick();playing=false;KillTimer(w,2);}
        else{animation_start=Clock::now();playing=true;SetTimer(w,2,33,nullptr);}
        pose_dirty=true;render(w);
    }
    unsigned frames=0; double fastest=0,slowest=0;
    void stop_benchmark(HWND /*w*/,bool report){
        if(!benchmark)return;benchmark=false;
        double seconds=std::chrono::duration<double>(Clock::now()-started).count();
        if(report&&frames&&seconds>0){auto msg=L"Lowest FPS: "+std::to_wstring(1/slowest)+L"\nAverage FPS: "+std::to_wstring(frames/seconds)+L"\nHighest FPS: "+std::to_wstring(1/fastest)+L"\nAverage frame interval (ms): "+std::to_wstring(1000*seconds/frames)+L"\nResolution: "+std::to_wstring(width)+L" x "+std::to_wstring(height)+L"\n"+(direct?L"Direct":L"Off-screen")+L" | "+texture_filter_name(filter)+L" | VSync "+(direct?(vsync?L"On":L"Off"):L"N/A")+L"\nGPU: "+std::wstring(renderer->gpu.begin(),renderer->gpu.end());benchmark_result=std::move(msg);}else benchmark_result=L"Benchmark stopped. Start another run when ready.";
        sync_settings_panels();
    }
    void start_benchmark(HWND w){if(!renderer||benchmark||resize_pending||IsIconic(w))return;frames=0;fastest=slowest=0;started=previous=Clock::now();benchmark=true;benchmark_result=L"Running a 10-second benchmark...";sync_settings_panels();SetFocus(w);}

    void record_direct_failure(const std::exception& e){
        std::string reason=e.what();direct_fallback_reason.assign(reason.begin(),reason.end());
    }
    void rebuild(HWND w){
        stop_benchmark(w,false);KillTimer(w,1);resize_pending=false;pixels.clear();
        RECT r{};GetClientRect(w,&r);
        width=unsigned(std::clamp<LONG>(r.right,1,3840));height=unsigned(std::clamp<LONG>(r.bottom,1,2160));
        renderer.reset();pose_dirty=true;last_title={};
        auto create=[&]{return std::make_unique<VulkanTransport>(dll,textured?mp:flat_mp,textured?ap:flat_ap,width,height,filter,direct?w:nullptr,vsync,2,bool(model.pose_vertices));};
        try{renderer=create();if(direct)direct_fallback_reason.clear();}
        catch(const std::exception& e){
            if(!direct)throw;
            record_direct_failure(e);direct=false;renderer=create();
        }
        sync_settings_panels();
    }
    void render_frame(HWND w){
        update_pose();
        try{pixels=renderer->render(matrix());}
        catch(const std::exception&){
            if(!direct)throw;
            // A swapchain may become out of date when a window changes
            // monitor or size. Recreate once without restarting the CAT clock.
            rebuild(w);update_pose();
            try{pixels=renderer->render(matrix());}
            catch(const std::exception& e){
                if(!direct)throw;
                record_direct_failure(e);direct=false;rebuild(w);update_pose();
                pixels=renderer->render(matrix());
            }
        }
    }
    void toggle_fullscreen(HWND w){if(!fullscreen){placement.length=sizeof(placement);GetWindowPlacement(w,&placement);old_style=GetWindowLongPtrW(w,GWL_STYLE);MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&mi);fullscreen=true;SetWindowLongPtrW(w,GWL_STYLE,old_style&~WS_OVERLAPPEDWINDOW);SetWindowPos(w,HWND_TOP,mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,SWP_FRAMECHANGED);}else{fullscreen=false;SetWindowLongPtrW(w,GWL_STYLE,old_style);SetWindowPlacement(w,&placement);SetWindowPos(w,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}sync_settings_panels();}
    std::filesystem::path temp;
    std::vector<std::uint8_t> pixels;
    ~ModelWindow(){for(auto p:settings_panels)if(p&&IsWindow(p))DestroyWindow(p);if(filter_panel&&IsWindow(filter_panel))DestroyWindow(filter_panel);if(panel&&IsWindow(panel))DestroyWindow(panel);renderer.reset();if(!temp.empty()){std::error_code ec;std::filesystem::remove_all(temp,ec);}}
    void overlay(HDC dc,RECT r){
        auto m=matrix();
        auto project=[&](std::array<double,3> v){double x=m[0]*v[0]+m[4]*v[1]+m[8]*v[2]+m[12],y=m[1]*v[0]+m[5]*v[1]+m[9]*v[2]+m[13];return POINT{LONG((x+1)*r.right/2),LONG((y+1)*r.bottom/2)};};
        auto line=[&](POINT a,POINT b){MoveToEx(dc,a.x,a.y,nullptr);LineTo(dc,b.x,b.y);};
        auto pen=CreatePen(PS_SOLID,1,RGB(120,140,150));auto old=SelectObject(dc,pen);
        if(grid)for(int i=-5;i<=5;++i){double t=i*.1;line(project({t,-.5,-.5}),project({t,-.5,.5}));line(project({-.5,-.5,t}),project({.5,-.5,t}));}
        if(wire){for(auto& f:model.mesh.faces)for(size_t i=0;i<f.corners.size();++i)line(project(model.mesh.vertices.at(f.corners[i].vertex)),project(model.mesh.vertices.at(f.corners[(i+1)%f.corners.size()].vertex)));}
        SelectObject(dc,old);DeleteObject(pen);
        if(radar){SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(230,230,230));auto t=L"X: "+std::to_wstring(int(posx))+L"  Y: "+std::to_wstring(int(posy))+L"  Z: "+std::to_wstring(int(posz));TextOutW(dc,12,r.bottom-25,t.c_str(),int(t.size()));}
        if(axes||compass){SetBkMode(dc,TRANSPARENT);for(int i=0;i<3;++i){auto color=i==0?RGB(255,70,70):i==1?RGB(70,230,90):RGB(80,150,255);auto p=CreatePen(PS_SOLID,4,color);old=SelectObject(dc,p);std::array<double,3> v{};v[i]=.65;auto a=project({0,0,0}),b=project(v);wchar_t label=L'X'+i;SetTextColor(dc,color);if(axes){line(a,b);TextOutW(dc,b.x,b.y,&label,1);}if(compass){POINT o{75,75},end{o.x+LONG(m[i*4]*width/std::min(width,height)*40/zoom),o.y+LONG(m[i*4+1]*height/std::min(width,height)*40/zoom)};line(o,end);TextOutW(dc,end.x,end.y,&label,1);}SelectObject(dc,old);DeleteObject(p);}}
    }
    void render(HWND w){sync_panel();if(!renderer||resize_pending||IsIconic(w))return;auto start=std::chrono::steady_clock::now();render_frame(w);for(size_t i=0;i<pixels.size();i+=4)std::swap(pixels[i],pixels[i+2]);if(!direct)InvalidateRect(w,nullptr,FALSE);double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();auto title=L"Native Vulkan | "+std::to_wstring(width)+L" x "+std::to_wstring(height)+L" | "+(direct?L"Direct":direct_fallback_reason.empty()?L"Off-screen":L"Off-screen (fallback)")+L" | "+texture_filter_name(filter)+L" | "+std::to_wstring(ms)+L" ms/frame";if(model.pose_vertices){if(model.animation_diagnostic)title+=L" | "+model.animation_diagnostic(last_tick);title+=L" | "+std::wstring(model.animation_label.begin(),model.animation_label.end())+L" | Frame "+std::to_wstring(last_tick/2184+1)+L"/"+std::to_wstring(model.animation_ticks/2184)+(playing?L" | Pause: Space":L" | Play: Space");}auto now=Clock::now();if(now-last_title>std::chrono::milliseconds(250)){SetWindowTextW(w,title.c_str());last_title=now;}}
};
inline LRESULT CALLBACK camera_panel_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto* s=reinterpret_cast<ModelWindow*>(GetWindowLongPtrW(w,GWLP_USERDATA));auto owner=GetWindow(w,GW_OWNER);
    if(msg==WM_CREATE){s=static_cast<ModelWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));s->panel=w;
        auto child=[&](const wchar_t* cls,const wchar_t* name,DWORD style,int x,int y,int width,int height,int id){return CreateWindowExW(0,cls,name,WS_CHILD|WS_VISIBLE|style,x,y,width,height,w,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);};
        for(int i=0;i<7;++i){int y=12+i*52;s->labels[i]=child(L"STATIC",L"",0,12,y,280,20,0);child(L"BUTTON",L"-",0,12,y+22,32,24,100+i*2);s->sliders[i]=child(L"SCROLLBAR",L"",SBS_HORZ,50,y+22,230,24,200+i);SetScrollRange(s->sliders[i],SB_CTL,i<3?-4096:i<6?0:15,i<3?4096:i<6?360:1200,FALSE);child(L"BUTTON",L"+",0,286,y+22,32,24,101+i*2);}
        const wchar_t* dirs[]={L"Front",L"Right",L"Back",L"Left",L"Top",L"Bottom",L"Reset",L"Close"};for(int i=0;i<8;++i)child(L"BUTTON",dirs[i],0,12+(i%4)*78,382+(i/4)*30,75,26,300+i);s->sync_panel();return 0;}
    if(!s)return DefWindowProcW(w,msg,wp,lp);
    try{if(msg==WM_HSCROLL&&lp){int i=GetDlgCtrlID(reinterpret_cast<HWND>(lp))-200;if(i>=0&&i<7){int v=s->value(i),step=i<3?32:i<6?1:5;SCROLLINFO info{sizeof(info),SIF_TRACKPOS};switch(LOWORD(wp)){case SB_THUMBTRACK:case SB_THUMBPOSITION:GetScrollInfo(s->sliders[i],SB_CTL,&info);v=info.nTrackPos;break;case SB_LINELEFT:v-=step;break;case SB_LINERIGHT:v+=step;break;case SB_PAGELEFT:v-=step*10;break;case SB_PAGERIGHT:v+=step*10;break;default:return 0;}s->set_value(i,v);s->render(owner);}return 0;}
    if(msg==WM_COMMAND){int id=LOWORD(wp);if(id>=100&&id<114){int i=(id-100)/2,step=i<3?32:i<6?1:5;s->set_value(i,s->value(i)+(id%2?step:-step));}else if(id>=300&&id<=305){s->yaw=(id<304?id-300:0)*std::numbers::pi/2;s->pitch=id==304?std::numbers::pi/2:id==305?-std::numbers::pi/2:0;s->roll=0;}else if(id==306){s->yaw=.4;s->pitch=.15;s->roll=s->posx=s->posy=s->posz=s->panx=s->pany=0;s->zoom=1;}else if(id==307){ShowWindow(w,SW_HIDE);SetFocus(owner);return 0;}else return 0;s->render(owner);return 0;}
    if(msg==WM_CLOSE){ShowWindow(w,SW_HIDE);return 0;}if(msg==WM_NCDESTROY){s->panel=nullptr;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    }catch(const std::exception& e){MessageBoxA(w,e.what(),"Camera controls",MB_ICONERROR);}return DefWindowProcW(w,msg,wp,lp);
}
inline void show_camera_panel(HWND owner,ModelWindow& s){if(!s.panel){WNDCLASSW c{};c.lpfnWndProc=camera_panel_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWCameraPanel";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);RegisterClassW(&c);RECT r{};GetWindowRect(owner,&r);MONITORINFO monitor{sizeof(monitor)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor);const int x=std::clamp<int>(r.right,monitor.rcWork.left,std::max<int>(monitor.rcWork.left,monitor.rcWork.right-350));const int y=std::clamp<int>(r.top,monitor.rcWork.top,std::max<int>(monitor.rcWork.top,monitor.rcWork.bottom-490));auto p=CreateWindowExW(WS_EX_TOOLWINDOW,c.lpszClassName,L"Camera controls (F6)",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,x,y,350,490,owner,nullptr,c.hInstance,&s);if(!p)throw std::runtime_error("Cannot create camera panel");}s.sync_panel();ShowWindow(s.panel,SW_SHOW);SetForegroundWindow(s.panel);}
inline LRESULT CALLBACK filter_panel_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto* s=reinterpret_cast<ModelWindow*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    auto owner=GetWindow(w,GW_OWNER);
    if(msg==WM_CREATE){
        s=static_cast<ModelWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));s->filter_panel=w;
        auto child=[&](const wchar_t* cls,const wchar_t* name,DWORD style,int x,int y,int width,int height,int id){
            auto ctl=CreateWindowExW(0,cls,name,WS_CHILD|WS_VISIBLE|style,x,y,width,height,w,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            if(ctl)SendMessageW(ctl,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
            return ctl;
        };
        child(L"BUTTON",L"Texture filtering",BS_GROUPBOX,12,10,304,119,0);
        child(L"BUTTON",L"Nearest Neighbour (Original / unfiltered)",BS_AUTORADIOBUTTON|WS_GROUP|WS_TABSTOP,22,33,286,24,400);
        child(L"BUTTON",L"Bilinear",BS_AUTORADIOBUTTON|WS_TABSTOP,22,61,286,24,401);
        child(L"BUTTON",L"Bicubic",BS_AUTORADIOBUTTON|WS_TABSTOP,22,89,286,24,402);
        child(L"BUTTON",L"Close",BS_PUSHBUTTON|WS_GROUP|WS_TABSTOP,232,140,84,28,403);
        s->sync_filter_panel();return 0;
    }
    if(!s)return DefWindowProcW(w,msg,wp,lp);
    if(msg==WM_COMMAND){
        int id=LOWORD(wp);
        if(id>=400&&id<=402&&HIWORD(wp)==BN_CLICKED){
            try{s->set_filter(owner,texture_filter_from(unsigned(id-400)));}
            catch(const std::exception& e){s->sync_filter_panel();MessageBoxA(w,e.what(),"Texture filtering",MB_ICONERROR);}
            return 0;
        }
        if(id==403){ShowWindow(w,SW_HIDE);SetFocus(owner);return 0;}
    }
    if(msg==WM_CLOSE){ShowWindow(w,SW_HIDE);SetFocus(owner);return 0;}
    if(msg==WM_NCDESTROY){s->filter_panel=nullptr;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    return DefWindowProcW(w,msg,wp,lp);
}
inline void show_filter_panel(HWND owner,ModelWindow& s){
    if(!s.filter_panel){
        WNDCLASSW c{};c.lpfnWndProc=filter_panel_proc;c.hInstance=GetModuleHandleW(nullptr);
        c.lpszClassName=L"WCWTextureFilterPanel";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);RegisterClassW(&c);
        constexpr DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU;
        RECT bounds{0,0,328,180};AdjustWindowRectEx(&bounds,style,FALSE,WS_EX_TOOLWINDOW);
        RECT r{};GetWindowRect(owner,&r);MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor);
        const int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
        const int x=std::clamp<int>(r.right,monitor.rcWork.left,std::max<int>(monitor.rcWork.left,monitor.rcWork.right-width));
        const int y=std::clamp<int>(r.top,monitor.rcWork.top,std::max<int>(monitor.rcWork.top,monitor.rcWork.bottom-height));
        auto p=CreateWindowExW(WS_EX_TOOLWINDOW,c.lpszClassName,L"Texture filtering (F4)",style,x,y,width,height,owner,nullptr,c.hInstance,&s);
        if(!p)throw std::runtime_error("Cannot create texture filtering panel");
    }
    s.sync_filter_panel();ShowWindow(s.filter_panel,SW_SHOW);SetForegroundWindow(s.filter_panel);
}

struct ViewerSettingsCreate {ModelWindow* model;ViewerSettings kind;};
inline LRESULT CALLBACK settings_panel_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto* s=reinterpret_cast<ModelWindow*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    auto owner=GetWindow(w,GW_OWNER);
    if(msg==WM_CREATE){
        auto* args=static_cast<ViewerSettingsCreate*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        s=args->model;
        SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));
        s->settings_panels[static_cast<unsigned>(args->kind)]=w;
        auto child=[&](const wchar_t* cls,const wchar_t* name,DWORD style,int x,int y,int width,int height,int id){
            auto ctl=CreateWindowExW(0,cls,name,WS_CHILD|WS_VISIBLE|style,x,y,width,height,w,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            if(ctl)SendMessageW(ctl,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
            return ctl;
        };
        const auto radio=BS_AUTORADIOBUTTON|WS_TABSTOP;
        int close_y=152;
        switch(args->kind){
        case ViewerSettings::Renderer:
            child(L"BUTTON",L"Render path",BS_GROUPBOX,12,10,330,95,0);
            child(L"BUTTON",L"Off-screen Vulkan",radio|WS_GROUP,22,32,308,26,500);
            child(L"BUTTON",L"Direct Vulkan (Default)",radio,22,63,308,26,501);
            child(L"STATIC",L"",0,12,112,330,74,502);
            close_y=192;
            break;
        case ViewerSettings::Vsync:
            child(L"BUTTON",L"Vertical synchronization",BS_GROUPBOX,12,10,330,95,0);
            child(L"BUTTON",L"On",radio|WS_GROUP,22,32,308,26,510);
            child(L"BUTTON",L"Off",radio,22,63,308,26,511);
            child(L"STATIC",L"Applies to Direct Vulkan presentation. Off-screen rendering is not synchronized to the display.",0,12,112,330,38,0);
            break;
        case ViewerSettings::Benchmark:
            child(L"BUTTON",L"Start (10 seconds)",BS_PUSHBUTTON|WS_TABSTOP,12,10,158,28,520);
            child(L"BUTTON",L"Stop",BS_PUSHBUTTON|WS_TABSTOP,180,10,162,28,521);
            child(L"STATIC",L"",SS_LEFT,12,48,330,180,522);
            close_y=234;
            break;
        case ViewerSettings::Display:
            child(L"BUTTON",L"Display mode",BS_GROUPBOX,12,10,330,95,0);
            child(L"BUTTON",L"Windowed",radio|WS_GROUP,22,32,308,26,530);
            child(L"BUTTON",L"Borderless fullscreen",radio,22,63,308,26,531);
            child(L"STATIC",L"Switches the preview's display mode without changing the model or texture filter.",0,12,112,330,38,0);
            break;
        }
        child(L"BUTTON",L"Close",BS_PUSHBUTTON|WS_GROUP|WS_TABSTOP,258,close_y,84,28,599);
        s->sync_settings_panels();return 0;
    }
    if(!s)return DefWindowProcW(w,msg,wp,lp);
    if(msg==WM_CLOSE){ShowWindow(w,SW_HIDE);SetFocus(owner);return 0;}
    if(msg==WM_NCDESTROY){
        for(auto& panel:s->settings_panels)if(panel==w)panel=nullptr;
        SetWindowLongPtrW(w,GWLP_USERDATA,0);
    }
    if(msg==WM_COMMAND&&HIWORD(wp)==BN_CLICKED){
        try{
            switch(LOWORD(wp)){
            case 500:case 501:{
                const bool requested=LOWORD(wp)==501;
                if(requested!=s->direct){
                    s->direct=requested;s->direct_fallback_reason.clear();s->rebuild(owner);
                    if(s->direct)s->wire=s->grid=s->axes=s->compass=s->radar=false;
                    s->last_title={};s->render(owner);
                    if(requested&&!s->direct)MessageBoxW(w,s->direct_fallback_reason.c_str(),L"Direct unavailable — off-screen active",MB_ICONINFORMATION);
                }
                break;
            }
            case 510:case 511:{
                const bool requested=LOWORD(wp)==510;
                if(requested!=s->vsync){s->vsync=requested;if(s->direct){s->rebuild(owner);s->last_title={};s->render(owner);}}
                break;
            }
            case 520:s->start_benchmark(owner);break;
            case 521:s->stop_benchmark(owner,false);break;
            case 530:case 531:
                if(s->fullscreen!=(LOWORD(wp)==531))s->toggle_fullscreen(owner);
                break;
            case 599:ShowWindow(w,SW_HIDE);SetFocus(owner);return 0;
            default:return DefWindowProcW(w,msg,wp,lp);
            }
            s->sync_settings_panels();return 0;
        }catch(const std::exception& e){s->sync_settings_panels();MessageBoxA(w,e.what(),"Viewer settings",MB_ICONERROR);return 0;}
    }
    return DefWindowProcW(w,msg,wp,lp);
}
inline void show_settings_panel(HWND owner,ModelWindow& s,ViewerSettings kind){
    auto p=s.settings_window(kind);
    if(!p){
        WNDCLASSW c{};c.lpfnWndProc=settings_panel_proc;c.hInstance=GetModuleHandleW(nullptr);
        c.lpszClassName=L"WCWViewerSettings";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);RegisterClassW(&c);
        constexpr DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU;
        RECT bounds{0,0,354,kind==ViewerSettings::Benchmark?274:kind==ViewerSettings::Renderer?232:192};
        AdjustWindowRectEx(&bounds,style,FALSE,WS_EX_TOOLWINDOW);
        RECT r{};GetWindowRect(owner,&r);MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor);
        const int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
        const int x=std::clamp<int>(r.right,monitor.rcWork.left,std::max<int>(monitor.rcWork.left,monitor.rcWork.right-width));
        const int y=std::clamp<int>(r.top,monitor.rcWork.top,std::max<int>(monitor.rcWork.top,monitor.rcWork.bottom-height));
        const wchar_t* titles[]={L"Renderer (F2)",L"VSync (F3)",L"Benchmark (F5)",L"Display (F11)"};
        ViewerSettingsCreate args{&s,kind};
        p=CreateWindowExW(WS_EX_TOOLWINDOW,c.lpszClassName,titles[static_cast<unsigned>(kind)],style,x,y,width,height,owner,nullptr,c.hInstance,&args);
        if(!p)throw std::runtime_error("Cannot create viewer settings panel");
    }
    s.sync_settings_panels();ShowWindow(p,SW_SHOW);SetForegroundWindow(p);
}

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
        case WM_SIZE:if(s&&s->renderer){
            s->stop_benchmark(w,false);KillTimer(w,1);s->resize_pending=true;
            if(wp!=SIZE_MINIMIZED){if(!SetTimer(w,1,150,nullptr)){s->rebuild(w);s->render(w);}}
        }return 0;
        case WM_TIMER:if(s&&wp==1){KillTimer(w,1);if(!IsIconic(w)){s->rebuild(w);s->render(w);}}else if(s&&wp==2&&s->playing&&!s->benchmark&&!IsIconic(w))s->render(w);return 0;
        case WM_COMMAND:if(s){switch(LOWORD(wp)){
            case 905:show_settings_panel(w,*s,ViewerSettings::Renderer);return 0;
            case 906:show_settings_panel(w,*s,ViewerSettings::Vsync);return 0;
            case 904:show_filter_panel(w,*s);return 0;
            case 901:show_settings_panel(w,*s,ViewerSettings::Benchmark);return 0;
            case 902:show_camera_panel(w,*s);return 0;
            case 907:show_settings_panel(w,*s,ViewerSettings::Display);return 0;
            case 903:s->toggle_animation(w);return 0;
            default:break;}}break;
        case WM_KEYDOWN:if(s){
            if(wp>=VK_F1&&wp<=VK_F12){
                if(auto command=viewer_tool_command(unsigned(wp-VK_F1+1))){
                    if(!(lp & (1L<<30)))SendMessageW(w,WM_COMMAND,command,0);
                    return 0;
                }
            }
            switch(wp){case VK_ESCAPE:if(s->benchmark){s->stop_benchmark(w,false);return 0;}break;case '1':s->wire=!s->wire;goto overlay_mode;case '2':s->grid=!s->grid;goto overlay_mode;case '3':s->axes=!s->axes;goto overlay_mode;case '5':s->radar=!s->radar;goto overlay_mode;case '4':s->compass=!s->compass;overlay_mode:if(s->direct){s->direct=false;s->direct_fallback_reason.clear();s->rebuild(w);}break;case VK_SPACE:if(s->model.pose_vertices){s->toggle_animation(w);return 0;}break;case VK_HOME:if(s->model.pose_vertices){s->paused_tick=0;s->animation_start=ModelWindow::Clock::now();s->pose_dirty=true;}break;case 'T':s->textured=!s->textured;s->rebuild(w);break;case VK_LEFT:if(GetKeyState(VK_SHIFT)&0x8000)s->posx=std::max(-4096.,s->posx-32);else s->yaw-=.05;break;case VK_RIGHT:if(GetKeyState(VK_SHIFT)&0x8000)s->posx=std::min(4096.,s->posx+32);else s->yaw+=.05;break;case VK_UP:if(GetKeyState(VK_SHIFT)&0x8000)s->posz=std::min(4096.,s->posz+32);else s->pitch-=.05;break;case VK_DOWN:if(GetKeyState(VK_SHIFT)&0x8000)s->posz=std::max(-4096.,s->posz-32);else s->pitch+=.05;break;case 'A':s->roll-=3;break;case 'D':s->roll+=3;break;case 'W':s->posy=std::min(4096.,s->posy+32);break;case 'S':s->posy=std::max(-4096.,s->posy-32);break;case 'R':s->yaw=.4;s->pitch=.15;s->roll=s->panx=s->pany=s->posx=s->posy=s->posz=0;s->zoom=1;break;default:return DefWindowProcW(w,msg,wp,lp);}s->render(w);}return 0;
        case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);if(s&&s->direct){EndPaint(w,&ps);if(s->renderer&&!s->playing&&!s->benchmark)s->render(w);return 0;}RECT r{};GetClientRect(w,&r);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));if(s&&!s->pixels.empty()){BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=s->width;bi.bmiHeader.biHeight=-static_cast<LONG>(s->height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;StretchDIBits(dc,0,0,r.right,r.bottom,0,0,s->width,s->height,s->pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);s->overlay(dc,r);}EndPaint(w,&ps);return 0;}
        case WM_NCDESTROY:KillTimer(w,1);KillTimer(w,2);SetWindowLongPtrW(w,GWLP_USERDATA,0);return DefWindowProcW(w,msg,wp,lp);
        }
    }catch(const std::exception& e){if(s){s->stop_benchmark(w,false);s->playing=false;KillTimer(w,2);}MessageBoxA(w,e.what(),"Model preview error",MB_ICONERROR);return 0;}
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
inline void open_model_session_window(HWND owner,ModelSession model){
    if(model.mesh.vertices.empty()||model.mesh.faces.empty())throw std::runtime_error("Empty model");
    auto dll=discover_model_renderer();if(dll.empty())dll=model_pick(owner,L"Vulkan renderer DLL (*.dll)\0*.dll\0");if(dll.empty())return;
    auto s=std::make_unique<ModelWindow>();s->model=std::move(model);
    std::array<double,3> lo=s->model.mesh.vertices.front(),hi=lo;
    for(auto v:s->model.mesh.vertices)for(int i=0;i<3;++i){lo[i]=std::min(lo[i],v[i]);hi[i]=std::max(hi[i],v[i]);}
    if(s->model.animation_bounds){lo=(*s->model.animation_bounds)[0];hi=(*s->model.animation_bounds)[1];}
    double extent=std::max({hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2]});if(!std::isfinite(extent)||extent<=0)throw std::runtime_error("Invalid model extent");
    for(unsigned i=0;i<3;++i)s->animation_center[i]=(lo[i]+hi[i])*.5;
    s->animation_extent=extent;
    if(s->model.animation_bounds){
        for(unsigned mask=0;mask<8;++mask){
            std::array<double,3> v{};
            for(unsigned i=0;i<3;++i)v[i]=((mask&(1u<<i)?hi[i]:lo[i])-s->animation_center[i])/extent;
            s->camera_bounds.push_back(v);
        }
    }
    if(s->model.pose_vertices){
        if(!s->model.animation_ticks)throw std::runtime_error("Empty CAT duration");
        for(auto& t:triangulate(s->model.mesh))for(auto c:t.corners)s->animation_corners.push_back(c.vertex);
    }
    for(auto& v:s->model.mesh.vertices)for(int i=0;i<3;++i)v[i]=(v[i]-s->animation_center[i])/extent;
    auto mesh=prepare_model(s->model);
    wchar_t dir[MAX_PATH]{},name[MAX_PATH]{};if(!GetTempPathW(MAX_PATH,dir)||!GetTempFileNameW(dir,L"wcw",0,name))throw std::runtime_error("Cannot allocate renderer directory");
    DeleteFileW(name);if(!CreateDirectoryW(name,nullptr))throw std::runtime_error("Cannot create renderer directory");s->temp=name;
    auto mp=s->temp/L"mesh.bin",ap=s->temp/L"atlas.rgba";model_write(mp,mesh.payload.data(),mesh.payload.size());model_write(ap,mesh.atlas.image.pixels.data(),mesh.atlas.image.pixels.size()*4);
    s->dll=dll;s->mp=mp;s->ap=ap;
    auto flat=make_vulkan_mesh(s->model.mesh,{});s->flat_mp=s->temp/L"flat.bin";s->flat_ap=s->temp/L"flat.rgba";model_write(s->flat_mp,flat.payload.data(),flat.payload.size());model_write(s->flat_ap,flat.atlas.image.pixels.data(),flat.atlas.image.pixels.size()*4);
    WNDCLASSW c{};c.lpfnWndProc=model_window_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWNativeModelPreview";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&c);
    auto w=CreateWindowExW(0,c.lpszClassName,L"Native Vulkan model preview",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,800,700,owner,nullptr,c.hInstance,s.get());if(!w)throw std::runtime_error("Cannot create model window");
    struct WindowGuard{HWND w;~WindowGuard(){if(IsWindow(w))DestroyWindow(w);}} guard{w};
    auto menu=CreateMenu();for(auto tool:viewer_tools)AppendMenuW(menu,MF_STRING,tool.command,tool.label);if(s->model.pose_vertices)AppendMenuW(menu,MF_STRING,903,L"Play / pause (Space)");SetMenu(w,menu);
    ShowWindow(w,SW_SHOW);s->rebuild(w);s->render(w);if(s->model.pose_vertices)s->toggle_animation(w);EnableWindow(owner,FALSE);
    MSG msg{};while(IsWindow(w)){
        if(s->benchmark&&!PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE)){
            try{s->yaw+=.01;s->render(w);if(!s->benchmark)continue;if(!s->direct)UpdateWindow(w);auto now=ModelWindow::Clock::now();double dt=std::chrono::duration<double>(now-s->previous).count();s->previous=now;if(dt>0){++s->frames;s->fastest=s->fastest?std::min(s->fastest,dt):dt;s->slowest=std::max(s->slowest,dt);}if(now-s->started>=std::chrono::seconds(10))s->stop_benchmark(w,true);}
            catch(const std::exception& e){s->stop_benchmark(w,false);MessageBoxA(w,e.what(),"Benchmark error",MB_ICONERROR);}continue;
        }
        auto result=GetMessageW(&msg,nullptr,0,0);if(result<=0){if(result==0)PostQuitMessage(static_cast<int>(msg.wParam));break;}// Route assigned function keys from any owned settings panel, including child buttons.
        if(msg.message==WM_KEYDOWN&&((msg.wParam>=VK_F1&&msg.wParam<=VK_F12&&viewer_tool_command(unsigned(msg.wParam-VK_F1+1)))||(msg.wParam==VK_ESCAPE&&s->benchmark))){
            auto root=GetAncestor(msg.hwnd,GA_ROOT);
            if(root==w||GetWindow(root,GW_OWNER)==w){SendMessageW(w,msg.message,msg.wParam,msg.lParam);continue;}
        }
        // Modeless settings windows support normal Tab/arrow/button keyboard navigation.
        auto root=GetAncestor(msg.hwnd,GA_ROOT);
        if(root&&((root==s->filter_panel)||std::find(s->settings_panels.begin(),s->settings_panels.end(),root)!=s->settings_panels.end())&&IsDialogMessageW(root,&msg))continue;
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    EnableWindow(owner,TRUE);SetActiveWindow(owner);
}
inline void open_model_window(HWND owner){
    auto obj=model_pick(owner,L"Wavefront OBJ (*.obj)\0*.obj\0");if(obj.empty())return;
    open_model_session_window(owner,load_model_session(obj));
}

}

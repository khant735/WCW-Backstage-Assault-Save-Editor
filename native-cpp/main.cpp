#include <windows.h>
#include <commdlg.h>
#include <optional>
#include "save_io.hpp"
#include "roster_core.hpp"
#include "roster_names.hpp"
namespace {
std::optional<wcw::Save> loaded;
HWND status{}, volumes[4]{}, wrestler{}, costume{}, arena{}, bonus{}, bonus_value{}, options[2]{};
bool dirty=false;
HWND control(HWND parent,const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int width,int height,int id=0) {
    return CreateWindowExW(0,cls,label,WS_CHILD|WS_VISIBLE|style,x,y,width,height,parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
}
int selection(HWND h) { return static_cast<int>(SendMessageW(h,CB_GETCURSEL,0,0)); }
void populate(HWND h,int count) {
    for(int i=0;i<count;++i) {
        auto label=std::to_wstring(i);
        SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
    }
    SendMessageW(h,CB_SETCURSEL,0,0);
}
void export_current(HWND window) {
    wchar_t path[32768]{};
    OPENFILENAMEW dlg{};
    dlg.lStructSize=sizeof(dlg); dlg.hwndOwner=window;
    dlg.lpstrFilter=L"Save files (*.sav)\\0*.sav\\0";
    dlg.lpstrFile=path; dlg.nMaxFile=32768; dlg.lpstrDefExt=L"sav";
    dlg.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetSaveFileNameW(&dlg)) return;
    try {
        wcw::export_save(path,*loaded);
        dirty=false;
        SetWindowTextW(status,L"Edited copy exported with repaired checksums.");
    } catch(const std::exception&) {
        MessageBoxW(window,L"Export failed. Choose a new destination filename.",L"Export failed",MB_OK|MB_ICONERROR);
    }
}
void edit(HWND window,int id) {
    if(!loaded) { MessageBoxW(window,L"Open a save first.",L"No save",MB_OK); return; }
    try {
        if(id==101) { export_current(window); return; }
        if(id==110) {
            auto staged=*loaded;
            for(int i=0;i<4;++i) wcw::set_setting(staged,i,selection(volumes[i]));
            *loaded=staged;
        } else if(id==120 || id==121) wcw::set_wrestler_locked(*loaded,selection(wrestler),id==121);
        else if(id==130 || id==131) {
            int i=selection(costume);
            if(i<0 || i>=static_cast<int>(wcw::costume_groups.size())) throw std::invalid_argument("Invalid group");
            wcw::set_costume_locked(*loaded,wcw::costume_groups[i],id==131);
        } else if(id==140) wcw::unlock_arena(*loaded,selection(arena));
        else if(id==150) wcw::set_bonus(*loaded,selection(bonus),selection(bonus_value));
        else if(id==160) {
            for(int i=0;i<2;++i) wcw::set_option(*loaded,i,SendMessageW(options[i],BM_GETCHECK,0,0)==BST_CHECKED);
        } else return;
        dirty=true;
        SetWindowTextW(status,L"Edited in memory. Export a new save to retain changes.");
    } catch(const std::exception&) { MessageBoxW(window,L"Invalid selection.",L"Edit failed",MB_OK|MB_ICONERROR); }
}
void open_save(HWND window) {
    if(dirty && MessageBoxW(window,L"Discard unsaved changes?",L"Open save",MB_YESNO|MB_ICONWARNING)!=IDYES) return;
    wchar_t path[32768]{};
    OPENFILENAMEW dlg{};
    dlg.lStructSize=sizeof(dlg); dlg.hwndOwner=window;
    dlg.lpstrFilter=L"Save files (*.sav)\0*.sav\0All files\0*.*\0";
    dlg.lpstrFile=path; dlg.nMaxFile=32768;
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg)) return;
    try {
        auto data=wcw::load_save(path);
        loaded=data; dirty=false;
        for(int i=0;i<2;++i) SendMessageW(options[i],BM_SETCHECK,(data[0x20C]&(1<<i))?BST_CHECKED:BST_UNCHECKED,0);
        { int i=selection(bonus); if(i>=0 && i<63) SendMessageW(bonus_value,CB_SETCURSEL,data[0x439+i],0); }
        for(int i=0;i<4;++i) SendMessageW(volumes[i],CB_SETCURSEL,data[0x208+i]<=16?data[0x208+i]:-1,0);
        SetWindowTextW(status,wcw::checksums_valid(data)?L"16 KB save loaded. Checksums valid.":L"16 KB save loaded. Checksum mismatch.");
    } catch(const std::exception&) {
        MessageBoxW(window,L"Unable to load an exact 16 KB save.",L"Load failed",MB_OK|MB_ICONERROR);
    }
}
constexpr wchar_t class_name[] = L"WCWSaveEditorNative";
LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w, LPARAM l) {
    switch (message) {
    case WM_CREATE:
        status=CreateWindowExW(0, L"STATIC",
            L"No save loaded. Native prototype.",
            WS_CHILD | WS_VISIBLE, 20, 20, 650, 40, window, nullptr,
            GetModuleHandleW(nullptr), nullptr);
        if(!status) return -1;
        if(!CreateWindowExW(0,L"BUTTON",L"Open save...",WS_CHILD|WS_VISIBLE|WS_TABSTOP,20,70,150,30,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(100)),GetModuleHandleW(nullptr),nullptr)) return -1;
        control(window,L"BUTTON",L"Export edited copy...",WS_TABSTOP,180,70,180,30,101);
        {
            constexpr const wchar_t* names[]={L"Speech Volume",L"Music Volume",L"Crowd Volume",L"Sound FX"};
            for(int i=0;i<4;++i) {
                control(window,L"STATIC",names[i],0,20,120+i*35,150,25);
                volumes[i]=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,180,120+i*35,100,250);
                if(!volumes[i]) return -1;
                populate(volumes[i],17);
            }
            control(window,L"BUTTON",L"Apply volumes",WS_TABSTOP,300,120,150,30,110);
            control(window,L"STATIC",L"Wrestler ID",0,20,280,150,25);
            wrestler=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,180,280,200,250);
            control(window,L"STATIC",L"Costume group ID",0,20,320,150,25);
            costume=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,180,320,200,250);
            control(window,L"STATIC",L"Arena",0,20,360,150,25);
            arena=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,180,360,180,250);
            if(!wrestler||!costume||!arena) return -1;
            for(auto name:wcw::roster_names) SendMessageW(wrestler,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
            SendMessageW(wrestler,CB_SETCURSEL,0,0);
            for(int i:wcw::costume_groups) {
                auto label=std::wstring(wcw::roster_names[i]);
                SendMessageW(costume,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
            }
            SendMessageW(costume,CB_SETCURSEL,0,0);
            for(auto name:{L"Truck Arena",L"Bathrooms",L"Block",L"Media Center",L"Locker Rooms",L"Loading Bay",L"Parking Garage"})
                SendMessageW(arena,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
            SendMessageW(arena,CB_SETCURSEL,0,0);
            control(window,L"BUTTON",L"Unlock",WS_TABSTOP,400,280,100,30,120);
            control(window,L"BUTTON",L"Lock",WS_TABSTOP,510,280,100,30,121);
            control(window,L"BUTTON",L"Unlock",WS_TABSTOP,400,320,100,30,130);
            control(window,L"BUTTON",L"Lock",WS_TABSTOP,510,320,100,30,131);
            control(window,L"BUTTON",L"Unlock",WS_TABSTOP,380,360,100,30,140);
            control(window,L"STATIC",L"Bonus attributes",0,20,400,150,25);
            bonus=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,180,400,200,250,151);
            bonus_value=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,400,400,80,250);
            if(!bonus||!bonus_value) return -1;
            for(int i=0;i<63;++i) SendMessageW(bonus,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wcw::roster_names[i]));
            SendMessageW(bonus,CB_SETCURSEL,0,0);
            populate(bonus_value,wcw::bonus_caps[0]+1);
            control(window,L"BUTTON",L"Apply bonus",WS_TABSTOP,500,400,120,30,150);
            options[0]=control(window,L"BUTTON",L"Option bit 0",BS_AUTOCHECKBOX|WS_TABSTOP,20,450,150,25);
            options[1]=control(window,L"BUTTON",L"Option bit 1",BS_AUTOCHECKBOX|WS_TABSTOP,180,450,150,25);
            if(!options[0]||!options[1]) return -1;
            control(window,L"BUTTON",L"Apply options",WS_TABSTOP,350,450,150,30,160);
        }
        return 0;
    case WM_CLOSE:
        if(dirty && MessageBoxW(window,L"Discard unsaved changes?",L"Close",MB_YESNO|MB_ICONWARNING)!=IDYES) return 0;
        DestroyWindow(window); return 0;
    case WM_COMMAND:
        if(LOWORD(w)==151 && HIWORD(w)==CBN_SELCHANGE) {
            int i=selection(bonus);
            if(i>=0 && i<63) {
                SendMessageW(bonus_value,CB_RESETCONTENT,0,0);
                populate(bonus_value,wcw::bonus_caps[i]+1);
                if(loaded) SendMessageW(bonus_value,CB_SETCURSEL,(*loaded)[0x439+i],0);
            }
            return 0;
        }
        if(LOWORD(w)==100 && HIWORD(w)==BN_CLICKED) { open_save(window); return 0; }
        if(HIWORD(w)==BN_CLICKED && LOWORD(w)>=101) { edit(window,LOWORD(w)); return 0; }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, w, l);
    }
    return DefWindowProcW(window,message,w,l);
}
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    wc.lpszClassName = class_name;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&wc)) return 1;
    HWND window = CreateWindowExW(0, class_name,
        L"WCW Backstage Assault Save Editor - Native Prototype",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 960, 720,
        nullptr, nullptr, instance, nullptr);
    if (!window) return 2;
    ShowWindow(window, show);
    MSG msg{};
    BOOL result;
    while ((result = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return result == -1 ? 3 : static_cast<int>(msg.wParam);
}

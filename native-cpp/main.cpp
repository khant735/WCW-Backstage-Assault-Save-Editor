#include <windows.h>
#include <commdlg.h>
#include <optional>
#include "save_io.hpp"
namespace {
std::optional<wcw::Save> loaded;
HWND status{};
void open_save(HWND window) {
    wchar_t path[32768]{};
    OPENFILENAMEW dlg{};
    dlg.lStructSize=sizeof(dlg); dlg.hwndOwner=window;
    dlg.lpstrFilter=L"Save files (*.sav)\0*.sav\0All files\0*.*\0";
    dlg.lpstrFile=path; dlg.nMaxFile=32768;
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg)) return;
    try {
        auto data=wcw::load_save(path);
        loaded=data;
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
        return 0;
    case WM_COMMAND:
        if(LOWORD(w)==100 && HIWORD(w)==BN_CLICKED) { open_save(window); return 0; }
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

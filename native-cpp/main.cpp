#include <set>
#include <windows.h>
#include <commdlg.h>
#include <optional>
#include "save_io.hpp"
#include "roster_core.hpp"
#include "unlock_core.hpp"
#include "roster_names.hpp"
#include "roster_costume_labels.hpp"
#include "wrestler_costume_index.hpp"
#include "../native/vulkan/animation/wcw_caw_menu_names.hpp"
#include "../native/vulkan/animation/wcw_caw_candidate_families.hpp"
#include "appearance_core.hpp"
#include "moveset_core.hpp"
#include "psx_disc.hpp"
#include "resource_export.hpp"
#include "roster_composite.hpp"
#include "roster_model.hpp"
#include "roster_cat_archive.hpp"
#include "roster_cat_csv.hpp"
#include "roster_animation_scene.hpp"
#include "pup_capture_pages.hpp"
#include "asset_browser_core.hpp"
#include "save_icon.hpp"
#include "save_icon_preferences.hpp"
#include "save_icon_filter_layout.hpp"
#include "png_core.hpp"
#include "model_window.hpp"
#include "../native/vulkan/animation/wcw_v3o.hpp"
#include "../native/vulkan/animation/wcw_cat_transform.hpp"
#include "hex_core.hpp"
#include "hex_fields.hpp"
#include <iomanip>
#include <sstream>
#include <memory>
#include <cmath>
#include <vector>
namespace {
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
HFONT ui_font{},hex_font{};
std::optional<wcw::Save> loaded,baseline;
HWND status{}, volumes[4]{}, bonus{}, bonus_value{}, options[2]{};
HWND caw_slot{}, caw_name[2]{}, caw_attr[8]{}, caw_points{}, caw_status{}, caw_apply{};
HWND appearance_group{}, appearance_value{}, appearance_param{}, appearance_bytes[4]{}, preset_wrestler{}, preset_costume{};
HWND copy_source{}, copy_parameters{};
bool dirty=false;
unsigned icon_frame=0;
HWND icon_animate{};
wcw::TextureFilter icon_display_filter=wcw::TextureFilter::Nearest;
std::wstring save_metadata;
std::wstring metadata_values[8];
HWND metadata_labels[8]{},metadata_fields[8]{};
void show_metadata(HWND w){
    if(!loaded)return;
    auto message=save_metadata+L"\nCurrent CRC16: "+(wcw::checksums_valid(*loaded)?std::wstring(L"Valid"):std::wstring(L"Needs repair on export"))+L"\nUnsaved edits: "+(dirty?L"Yes":L"No");
    MessageBoxW(w,message.c_str(),L"Save metadata",MB_OK);
}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int width,int height,int id=0) {
    auto h=CreateWindowExW(0,cls,label,WS_CHILD|WS_VISIBLE|style,x,y,width,height,parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(h)SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(ui_font),TRUE);return h;
}
int selection(HWND h) { return static_cast<int>(SendMessageW(h,CB_GETCURSEL,0,0)); }
void populate(HWND h,int count) {
    for(int i=0;i<count;++i) {
        auto label=std::to_wstring(i);
        SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
    }
    SendMessageW(h,CB_SETCURSEL,0,0);
}
void refresh_appearance() {
    if(!appearance_group) return;
    int g=selection(appearance_group), slot=selection(caw_slot);
    if(g<0 || g>=40) return;
    auto r=wcw::group_at(g);
    SendMessageW(appearance_value,CB_RESETCONTENT,0,0);
    populate(appearance_value,r.count);
    SendMessageW(appearance_param,CB_RESETCONTENT,0,0);
    populate(appearance_param,r.n);
    if(loaded && slot>=0 && slot<8) {
        auto b=wcw::caw_base(slot);
        SendMessageW(appearance_value,CB_SETCURSEL,(*loaded)[b+r.selector],0);
        if(r.n) for(int i=0;i<4;++i) SendMessageW(appearance_bytes[i],CB_SETCURSEL,(*loaded)[b+r.param+i],0);
    }
}
std::vector<std::uint8_t> read_database(HWND window,std::size_t size) {
    wchar_t path[32768]{};
    OPENFILENAMEW dlg{};
    dlg.lStructSize=sizeof(dlg); dlg.hwndOwner=window;
    dlg.lpstrFilter=L"Binary database (*.bin)\0*.bin\0";
    dlg.lpstrFile=path; dlg.nMaxFile=32768;
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg)) return {};
    std::ifstream in(std::filesystem::path(path),std::ios::binary);
    std::vector<std::uint8_t> data(size);
    if(!in.read(reinterpret_cast<char*>(data.data()),data.size()) || in.peek()!=std::char_traits<char>::eof() || in.bad())
        throw std::runtime_error("Invalid database size");
    return data;
}
void moveset_action(HWND window,int id) {
    int slot=selection(caw_slot);
    if(id==190) {
        auto blob=read_database(window,64*310);
        if(blob.empty()) return;
        wcw::import_moveset(*loaded,slot,selection(preset_wrestler),blob);
    } else if(id==191 || id==192) {
        auto blob=read_database(window,id==191?308:310);
        if(blob.empty()) return;
        wcw::set_moveset(*loaded,slot,blob);
    } else if(id==193) {
        auto bytes=wcw::get_moveset(*loaded,slot);
        wchar_t path[32768]{};
        OPENFILENAMEW dlg{};
        dlg.lStructSize=sizeof(dlg); dlg.hwndOwner=window;
        dlg.lpstrFilter=L"Moveset (*.bin)\0*.bin\0";
        dlg.lpstrFile=path; dlg.nMaxFile=32768; dlg.lpstrDefExt=L"bin";
        dlg.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
        if(!GetSaveFileNameW(&dlg)) return;
        HANDLE file=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot create new moveset");
        DWORD written=0;
        BOOL ok=WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr);
        CloseHandle(file);
        if(!ok || written!=bytes.size()) throw std::runtime_error("Incomplete moveset export");
        SetWindowTextW(status,L"Moveset exported.");
        return;
    } else return;
    dirty=true;
    SetWindowTextW(status,L"Moveset imported in memory. Export edited save.");
}
void refresh_caw() {
    int slot=selection(caw_slot);
    bool editable=false;
    if(loaded && slot>=0 && slot<8) {
        auto v=wcw::caw_values(*loaded,slot);
        editable=v.ident<64 && v.other!=255;
        auto names=wcw::caw_names(*loaded,slot);
        for(int i=0;i<2;++i) {
            std::wstring name(names[i].begin(),names[i].end());
            SetWindowTextW(caw_name[i],name.c_str());
        }
        for(int i=0;i<8;++i) SendMessageW(caw_attr[i],CB_SETCURSEL,v.attrs[i],0);
        SendMessageW(caw_points,CB_SETCURSEL,v.points,0);
    }
    refresh_appearance();
    EnableWindow(caw_apply,editable);
    for(auto h:caw_name) EnableWindow(h,editable);
    for(auto h:caw_attr) EnableWindow(h,editable);
    EnableWindow(caw_points,editable);
    SetWindowTextW(caw_status,editable?L"Standard limit: 70 combined points":L"No editable CAW selected");
}
std::string read_name(HWND h) {
    wchar_t buf[23]{};
    int n=GetWindowTextW(h,buf,23);
    std::string out;
    for(int i=0;i<n;++i) {
        if(buf[i]<32 || buf[i]>126) throw std::invalid_argument("ASCII name required");
        out.push_back(static_cast<char>(buf[i]));
    }
    return out;
}
void export_current(HWND window) {
    wchar_t path[32768]{};
    OPENFILENAMEW dlg{};
    dlg.lStructSize=sizeof(dlg); dlg.hwndOwner=window;
    dlg.lpstrFilter=L"Save files (*.sav)\0*.sav\0";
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
        if(id>=190 && id<=193) { moveset_action(window,id); return; }
        if(id==110) {
            auto staged=*loaded;
            for(int i=0;i<4;++i) wcw::set_setting(staged,i,selection(volumes[i]));
            *loaded=staged;
        } else if(id==150) wcw::set_bonus(*loaded,selection(bonus),selection(bonus_value));
        else if(id==160) {
            for(int i=0;i<2;++i) wcw::set_option(*loaded,i,SendMessageW(options[i],BM_GETCHECK,0,0)==BST_CHECKED);
        } else if(id==170) {
            auto staged=*loaded;
            int slot=selection(caw_slot);
            std::array<int,8> attrs{};
            for(int i=0;i<8;++i) attrs[i]=selection(caw_attr[i]);
            wcw::set_caw_names(staged,slot,read_name(caw_name[0]),read_name(caw_name[1]));
            wcw::set_caw(staged,slot,attrs,selection(caw_points));
            *loaded=staged;
            refresh_caw();
        } else if(id>=180 && id<=183) {
            int slot=selection(caw_slot), g=selection(appearance_group);
            if(id==180) wcw::set_appearance_selector(*loaded,slot,g,selection(appearance_value));
            if(id==181) {
                std::array<std::uint8_t,4> bytes{};
                for(int i=0;i<4;++i) {
                    int v=selection(appearance_bytes[i]);
                    if(v<0 || v>255) throw std::invalid_argument("Invalid colour byte");
                    bytes[i]=static_cast<std::uint8_t>(v);
                }
                wcw::set_colour_parameter(*loaded,slot,g,selection(appearance_param),bytes);
            }
            if(id==182) {
                std::size_t size=0;
                for(auto r:wcw::groups) size+=r.count*r.n*4;
                auto blob=read_database(window,size);
                if(blob.empty()) return;
                wcw::set_appearance_with_defaults(*loaded,slot,g,selection(appearance_value),blob);
            }
            if(id==183) {
                auto blob=read_database(window,64*984);
                if(blob.empty()) return;
                wcw::import_costume_preset(*loaded,slot,selection(preset_wrestler),selection(preset_costume),blob);
            }
            refresh_appearance();
        } else if(id==186) {
            std::array<int,1> groups{selection(appearance_group)};
            wcw::copy_appearance_groups(*loaded,selection(caw_slot),*loaded,selection(copy_source),groups,SendMessageW(copy_parameters,BM_GETCHECK,0,0)==BST_CHECKED);
            refresh_appearance();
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
    dlg.lpstrFilter=L"PS1 saves and cards\0*.sav;*.mcd;*.bin\0All files\0*.*\0";
    dlg.lpstrFile=path; dlg.nMaxFile=32768;
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg)) return;
    try {
        auto data=wcw::load_save(path);
        std::size_t n=0;while(n<64&&data[4+n])++n;
        std::wstring title;
        if(n){auto src=reinterpret_cast<const char*>(data.data()+4);int count=MultiByteToWideChar(932,0,src,static_cast<int>(n),nullptr,0);if(count>0){title.resize(count);MultiByteToWideChar(932,0,src,static_cast<int>(n),title.data(),count);}}
        auto size=std::filesystem::file_size(path);
        save_metadata=L"Title: "+(title.empty()?std::wstring(L"Untitled"):title)+L"\nFile: "+std::filesystem::path(path).filename().wstring()+L"\nSource format: "+(size==131072?L"PS1 memory card":L"Raw save")+L"\nSource bytes: "+std::to_wstring(size)+L"\nSave bytes: 16384\nIcon frames: "+std::to_wstring(wcw::save_icons(data).size());
        metadata_values[0]=title.empty()?L"Untitled":title;
        metadata_values[1]=std::filesystem::path(path).filename().wstring();
        metadata_values[2]=size==131072?L"PS1 memory card (extracted)":L"PS1 RAW single save";
        metadata_values[3]=size==131072?L"SLUS-01274 / WCWBSA":L"SLUS-01274 / WCWBSA (expected)";
        metadata_values[4]=size==131072?L"North America":L"North America (expected)";
        metadata_values[5]=L"16,384 bytes / "+std::to_wstring(data[3])+L" blocks (header)";
        metadata_values[6]=std::to_wstring(wcw::save_icons(data).size());
        loaded=data; baseline=data; dirty=false; icon_frame=0;
        refresh_caw();
        for(int i=0;i<2;++i) SendMessageW(options[i],BM_SETCHECK,(data[0x20C]&(1<<i))?BST_CHECKED:BST_UNCHECKED,0);
        { int i=selection(bonus); if(i>=0 && i<63) SendMessageW(bonus_value,CB_SETCURSEL,data[0x439+i],0); }
        for(int i=0;i<4;++i) SendMessageW(volumes[i],CB_SETCURSEL,data[0x208+i]<=16?data[0x208+i]:-1,0);
        SetWindowTextW(status,wcw::checksums_valid(data)?L"16 KB save loaded. Checksums valid.":L"16 KB save loaded. Checksum mismatch.");
    } catch(const std::exception&) {
        MessageBoxW(window,L"Unable to load a valid WCW save or memory card.",L"Load failed",MB_OK|MB_ICONERROR);
    }
}
void extract_disc(HWND window) {
    wchar_t path[32768]{};
    OPENFILENAMEW dlg{};
    dlg.lStructSize=sizeof(dlg);dlg.hwndOwner=window;
    dlg.lpstrFilter=L"Disc images (*.bin;*.cue;*.iso)\0*.bin;*.cue;*.iso\0";
    dlg.lpstrFile=path;dlg.nMaxFile=32768;
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg))return;
    try {
        wcw::PSXDisc disc(path);
        auto dest=std::filesystem::path(path);
        dest+=L".extracted";
        if(MessageBoxW(window,(L"Extract non-audio/non-FMV assets to:\n"+dest.wstring()).c_str(),L"Extract All",MB_OKCANCEL)!=IDOK)return;
        if(!std::filesystem::create_directory(dest))throw std::runtime_error("Destination exists");
        std::size_t index=0,errors=0;
        for(const auto& [name,entry]:disc.entries){
            if(name.ends_with(".XA")||name.ends_with(".STR"))continue;
            try{
                auto bytes=disc.read(name);
                wcw::TraversalBudget budget;
                auto tree=wcw::resource_tree(name,bytes,budget);
                wcw::export_resource_tree(tree,dest/(std::to_string(index++)+"_"+wcw::safe_component(name)));
            }catch(const std::exception&){++errors;}
        }
        auto msg=L"Extraction finished. Top-level failures: "+std::to_wstring(errors)+L". Inspect resource metadata for nested errors.";
        MessageBoxW(window,msg.c_str(),L"Extract All",MB_OK);
    }catch(const std::exception&){MessageBoxW(window,L"Disc extraction failed. Check image and destination.",L"Game Assets",MB_OK|MB_ICONERROR);}
}
void export_png_dialog(HWND w,const wcw::Image& im){
    wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;d.lpstrFilter=L"PNG image (*.png)\0*.png\0";d.lpstrFile=path;d.nMaxFile=32768;d.lpstrDefExt=L"png";d.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(GetSaveFileNameW(&d))wcw::write_payload(path,wcw::encode_png(im));
}
std::optional<wcw::CostumeNames> shared_costume_names;
void populate_named_costumes(HWND combo,int roster_row,const std::optional<wcw::CostumeNames>& names) {
    const int old=wcw::retained_costume_slot(selection(combo));
    SendMessageW(combo,CB_RESETCONTENT,0,0);
    if(roster_row<0||roster_row>=64)return;
    // No CBS_SORT: dropdown indices must remain the original slots 0-3,
    // including duplicate names used by some wrestlers.
    for(int slot=0;slot<4;++slot){
        const auto name=wcw::roster_costume_label(roster_row,slot,names);
        const std::wstring label(name.begin(),name.end());
        SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
    }
    SendMessageW(combo,CB_SETDROPPEDWIDTH,330,0);
    SendMessageW(combo,CB_SETCURSEL,old,0);
}
struct PreviewState {
    std::optional<wcw::CostumeNames> names;
    std::unique_ptr<wcw::PSXDisc> disc;
    std::vector<wcw::CompositedRegion> regions;
    HWND wrestler{},costume{},region{},mirror{},info{},cat_archive{},cat_clip{},cat_link{},opponent{},opponent_costume{},compare{};
    std::unique_ptr<wcw::RosterClipCatalog> clips;
    std::vector<std::string> archives;
    std::vector<size_t> clip_indices;
    std::vector<wcw::RosterLinkedClip> link_indices;
};
void populate_roster_links(PreviewState& s){
    SendMessageW(s.cat_link,CB_RESETCONTENT,0,0);s.link_indices.clear();
    int i=selection(s.cat_clip);
    if(s.clips&&i>=0&&size_t(i)<s.clip_indices.size()){
        s.link_indices=s.clips->linked_clips(s.clip_indices[i]);
        for(auto link:s.link_indices){
            auto name=s.clips->move_name(link.id);auto& archive=s.clips->entries().at(link.index).archive;
            std::wstring label=std::to_wstring(link.id)+L" | "+std::wstring(name.begin(),name.end())+
                L" | "+std::wstring(archive.begin(),archive.end())+L" | Link +"+std::to_wstring(link.field);
            SendMessageW(s.cat_link,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
        }
        if(!s.link_indices.empty())SendMessageW(s.cat_link,CB_SETCURSEL,0,0);
    }
    if(s.link_indices.empty())SendMessageW(s.cat_link,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"No linked clip"));
    if(s.link_indices.empty())SendMessageW(s.cat_link,CB_SETCURSEL,0,0);
    EnableWindow(s.compare,!s.link_indices.empty());
}
void populate_roster_clips(PreviewState& s){
    SendMessageW(s.cat_clip,CB_RESETCONTENT,0,0);s.clip_indices.clear();
    int a=selection(s.cat_archive),row=selection(s.wrestler);
    if(!s.clips||a<0||row<0||size_t(a)>=s.archives.size()){populate_roster_links(s);return;}
    auto& entries=s.clips->entries();
    if(a==0)s.clip_indices=s.clips->assigned_clips(unsigned(row));
    else for(size_t i=0;i<entries.size();++i){
        if(entries[i].archive==s.archives[a])s.clip_indices.push_back(i);
    }
    for(auto i:s.clip_indices){
        auto move=s.clips->move_name(entries[i].record.id);
        auto code=s.clips->move_code(entries[i].record.id);
        auto label=std::to_wstring(entries[i].record.id)+L" | "+std::wstring(move.begin(),move.end())+
                   L" | "+std::wstring(code.begin(),code.end())+
                   L" | Entry "+std::to_wstring(entries[i].record.ordinal);
        SendMessageW(s.cat_clip,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
    }
    if(!s.clip_indices.empty())SendMessageW(s.cat_clip,CB_SETCURSEL,0,0);
    populate_roster_links(s);
}
void select_roster_archive(PreviewState& s){
    if(!s.clips)return;
    // Default to the exact preset moves, not every record in the bank.
    SendMessageW(s.cat_archive,CB_SETCURSEL,0,0);
    populate_roster_clips(s);
}
void load_roster_clips(PreviewState& s){
    if(!s.disc)throw std::runtime_error("Open disc first");
    if(s.clips)return;
    s.clips=std::make_unique<wcw::RosterClipCatalog>(*s.disc);
    std::set<std::string> names;
    for(auto& e:s.clips->entries())names.insert(e.archive);
    s.archives={""};s.archives.insert(s.archives.end(),names.begin(),names.end());
    SendMessageW(s.cat_archive,CB_RESETCONTENT,0,0);
    SendMessageW(s.cat_archive,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Assigned moves (preset)"));
    for(size_t i=1;i<s.archives.size();++i){
        auto& a=s.archives[i];std::wstring name(a.begin(),a.end());
        SendMessageW(s.cat_archive,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name.c_str()));
    }
    select_roster_archive(s);
}
LRESULT CALLBACK preview_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto s=reinterpret_cast<PreviewState*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_CREATE){
        s=new PreviewState;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));
        control(w,L"BUTTON",L"Open disc...",WS_TABSTOP,12,12,110,28,1);
        s->wrestler=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,132,12,190,300,7);
        for(auto n:wcw::roster_names)SendMessageW(s->wrestler,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));
        SendMessageW(s->wrestler,CB_SETCURSEL,0,0);
        s->costume=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST,332,12,270,250);
        populate_named_costumes(s->costume,0,s->names);
        control(w,L"BUTTON",L"Load costume",WS_TABSTOP,612,12,120,28,2);
        s->region=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,12,50,210,280,3);
        s->mirror=control(w,L"BUTTON",L"Mirror horizontal",BS_AUTOCHECKBOX,232,50,180,28,4);
        control(w,L"BUTTON",L"Export BMP...",WS_TABSTOP,420,50,140,28,5);
        control(w,L"BUTTON",L"Export PNG...",WS_TABSTOP,568,50,140,28,6);
        control(w,L"BUTTON",L"Preview 3D",WS_TABSTOP,12,85,140,28,8);
        control(w,L"BUTTON",L"Export OBJ/MTL/PNG...",WS_TABSTOP,162,85,210,28,9);
        control(w,L"BUTTON",L"Load CAT catalogue",WS_TABSTOP,382,85,180,28,10);
        control(w,L"BUTTON",L"Preview CAT",WS_TABSTOP,570,85,140,28,13);
        s->cat_archive=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,12,120,210,300,11);
        s->cat_clip=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,232,120,300,300,12);
        SendMessageW(s->cat_clip,CB_SETDROPPEDWIDTH,560,0);
        control(w,L"BUTTON",L"Export CAT CSV...",WS_TABSTOP,538,120,172,28,18);
        control(w,L"STATIC",L"Linked clip:",0,12,157,100,24);
        s->cat_link=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,116,152,594,300,14);
        SendMessageW(s->cat_link,CB_SETDROPPEDWIDTH,600,0);
        control(w,L"STATIC",L"Opponent:",0,12,189,90,24);
        s->opponent=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,104,184,185,300,15);
        for(auto n:wcw::roster_names)SendMessageW(s->opponent,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));
        SendMessageW(s->opponent,CB_SETCURSEL,1,0);
        s->opponent_costume=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST,299,184,260,250,16);
        populate_named_costumes(s->opponent_costume,1,s->names);
        s->compare=control(w,L"BUTTON",L"Preview linked move",WS_TABSTOP,569,184,163,28,17);
        populate_roster_links(*s);
        s->info=control(w,L"STATIC",L"Select a game disc and costume.",0,12,219,700,40);
        return 0;
    }
    if(msg==WM_COMMAND&&s){
        try{
            if(LOWORD(wp)==1&&HIWORD(wp)==BN_CLICKED){
                wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;
                d.lpstrFilter=L"Disc images\0*.bin;*.cue;*.iso\0";d.lpstrFile=path;d.nMaxFile=32768;d.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
                if(GetOpenFileNameW(&d)){s->disc=std::make_unique<wcw::PSXDisc>(path);s->regions.clear();s->names.reset();s->clips.reset();s->archives.clear();s->clip_indices.clear();SendMessageW(s->cat_archive,CB_RESETCONTENT,0,0);SendMessageW(s->cat_clip,CB_RESETCONTENT,0,0);populate_roster_links(*s);
                    try { for(const auto& entry:s->disc->entries){const auto& n=entry.first; if(n=="FLUFF.OVR" || (n.size()>10 && n.substr(n.size()-10)=="/FLUFF.OVR")){auto raw=wcw::decodeCostumeNames(s->disc->read(n)); wcw::RosterResources resources(*s->disc); auto pch=wcw::RosterResources::member(resources.archive("DATA.BIG"),"DATA.BIG","wrestler.pch"); auto mapping=wrestler_pch::costume_indices(wcw::RosterResources::decoded(pch.data)); wcw::CostumeNames ordered{}; for(unsigned i=0;i<64;++i) { if(mapping[i]!=static_cast<unsigned>(wcw::researched_costume_ids[i]))throw std::runtime_error("Unsupported roster costume mapping"); ordered[i]=raw[mapping[i]]; } s->names=std::move(ordered); break;}} }catch(const std::exception&) {s->names.reset();}
                    shared_costume_names=s->names;
                    if(preset_costume && IsWindow(preset_costume)) populate_named_costumes(preset_costume,selection(preset_wrestler),shared_costume_names);
                    populate_named_costumes(s->costume,selection(s->wrestler),s->names);
                    populate_named_costumes(s->opponent_costume,selection(s->opponent),s->names);
                    SendMessageW(s->region,CB_RESETCONTENT,0,0);
                    std::wstring status=s->names?L"Disc loaded. Original costume names available.":L"Disc loaded. Using built-in USA costume names.";
                    try{load_roster_clips(*s);status+=L" "+std::to_wstring(s->clip_indices.size())+L" assigned moves ready.";}
                    catch(const std::exception& e){std::string error=e.what();status+=L" CAT: "+std::wstring(error.begin(),error.end());}
                    SetWindowTextW(s->info,status.c_str());}
            }else if(LOWORD(wp)==7&&HIWORD(wp)==CBN_SELCHANGE){
                populate_named_costumes(s->costume,selection(s->wrestler),s->names);
                select_roster_archive(*s);
            }else if(LOWORD(wp)==2&&HIWORD(wp)==BN_CLICKED){
                if(!s->disc)throw std::runtime_error("Open disc first");
                wcw::RosterResources resources(*s->disc);
                auto c=resources.costume(selection(s->wrestler),selection(s->costume));
                auto skin=resources.skin(c.preset);
                s->regions=wcw::composite_costume(c,skin,resources.archive("FLUFF.OVR"));
                for(auto& r:skin.layers)s->regions.push_back({"Skin: "+r.name,wcw::render_pup(wcw::RosterResources::decoded(r.data),skin.palette),{r.path}});
                for(auto& r:c.textures)s->regions.push_back({"PUP: "+r.name,wcw::render_pup(wcw::RosterResources::decoded(r.data)),{r.path}});
                SendMessageW(s->region,CB_RESETCONTENT,0,0);
                for(auto& r:s->regions){std::wstring n(r.name.begin(),r.name.end());SendMessageW(s->region,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n.c_str()));}
                SendMessageW(s->region,CB_SETCURSEL,0,0);SendMessageW(s->mirror,BM_SETCHECK,BST_UNCHECKED,0);
                auto ids=c.appearance_ids();
                 std::wstring info(skin.palette_name.begin(),skin.palette_name.end());
                 info+=L" | Menu size "+std::to_wstring(c.preset[0])+L" | Native body "+std::to_wstring(ids.body)+L" | Native hair "+std::to_wstring(ids.hair);
                 SetWindowTextW(s->info,info.c_str());
            }else if(LOWORD(wp)==10&&HIWORD(wp)==BN_CLICKED){
                load_roster_clips(*s);
                auto status=L"CAT catalogue: "+std::to_wstring(s->clips->entries().size())+L" candidate clips; choose assigned moves or a raw archive.";
                SetWindowTextW(s->info,status.c_str());
            }else if(LOWORD(wp)==11&&HIWORD(wp)==CBN_SELCHANGE){
                populate_roster_clips(*s);
            }else if(LOWORD(wp)==12&&HIWORD(wp)==CBN_SELCHANGE){
                populate_roster_links(*s);
            }else if(LOWORD(wp)==15&&HIWORD(wp)==CBN_SELCHANGE){
                populate_named_costumes(s->opponent_costume,selection(s->opponent),s->names);
            }else if(LOWORD(wp)==18&&HIWORD(wp)==BN_CLICKED){
                if(!s->clips)load_roster_clips(*s);
                int clip=selection(s->cat_clip);
                if(clip<0||size_t(clip)>=s->clip_indices.size())throw std::runtime_error("Select a CAT clip");
                size_t index=s->clip_indices[clip];
                const auto& ref=s->clips->entries().at(index);
                auto cat=s->clips->load(index);
                std::wstring proposed(ref.archive.begin(),ref.archive.end());
                proposed+=L"-"+std::to_wstring(ref.record.id)+L"-"+std::to_wstring(ref.record.ordinal)+L".csv";
                wchar_t path[32768]{};
                std::copy(proposed.begin(),proposed.end(),path);
                OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;
                d.lpstrFilter=L"CSV files\0*.csv\0";d.lpstrDefExt=L"csv";d.lpstrFile=path;d.nMaxFile=32768;
                d.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR;
                if(GetSaveFileNameW(&d)){
                    auto result=wcw::export_cat_csv(std::filesystem::path(path),ref,cat);
                    auto info=L"CAT CSV: "+std::to_wstring(cat.sections().size())+L" section(s), "+std::to_wstring(result.samples)+L" samples, "+std::to_wstring(result.events)+L" events; "+std::to_wstring(result.unavailable)+L" unavailable.";
                    SetWindowTextW(s->info,info.c_str());
                }
            }else if((LOWORD(wp)==8||LOWORD(wp)==9||LOWORD(wp)==13||LOWORD(wp)==17)&&HIWORD(wp)==BN_CLICKED){
                if(!s->disc)throw std::runtime_error("Open disc first");
                int wrestler=selection(s->wrestler),costume=selection(s->costume);
                if(wrestler<0||costume<0)throw std::runtime_error("Select wrestler and costume");
                wcw::RosterModelBuilder builder(*s->disc);
                auto model=builder.build(unsigned(wrestler),unsigned(costume));
                auto info=model.names.body+" + "+model.names.hair+" | "+std::to_string(model.mesh.faces.size())+" triangles; "+std::to_string(model.links.size())+" joint links; "+std::to_string(model.secondary_packets)+" secondary duplicates | Candidate RGBA atlas";
                SetWindowTextW(s->info,std::wstring(info.begin(),info.end()).c_str());
                if(LOWORD(wp)==8||LOWORD(wp)==13||LOWORD(wp)==17){
                    wcw::ModelSession session;
                    if(LOWORD(wp)==13||LOWORD(wp)==17){
                        if(!s->clips)load_roster_clips(*s);
                        int clip=selection(s->cat_clip);
                        if(clip<0||size_t(clip)>=s->clip_indices.size())throw std::runtime_error("Select a CAT clip");
                        size_t index=s->clip_indices[clip];
                        auto& ref=s->clips->entries().at(index);
                        session.animation_label=ref.archive+" | ID "+std::to_string(ref.record.id);
                        auto move_name=s->clips->move_name(ref.record.id);
                        if(!move_name.empty())session.animation_label+=" | "+move_name;
                        auto cat=s->clips->load(index);
                        session.animation_label+=" | "+std::to_string(cat.sections().size())+" section(s), "+std::to_string(cat.sections()[0].events.size())+" primary events";
                        size_t timing_warnings=0;
                        for(size_t j=0;j<cat.channels().size();++j){
                            auto t=cat.timing_reference(0,j);
                            timing_warnings+=t==wcw::CatTimingReference::referenced_header||t==wcw::CatTimingReference::referenced_nonbitmap||t==wcw::CatTimingReference::invalid_index;
                        }
                        if(timing_warnings)session.animation_label+=" | "+std::to_string(timing_warnings)+" timing warnings";
                        auto playback=wcw::roster_playback(std::move(model),std::move(cat),builder);
                        if(LOWORD(wp)==17){
                            int li=selection(s->cat_link),op=selection(s->opponent),cs=selection(s->opponent_costume);
                            if(li<0||size_t(li)>=s->link_indices.size()||op<0||cs<0)
                                throw std::runtime_error("Select a linked clip and opponent costume");
                            auto link=s->link_indices[li];
                            auto other=builder.build(unsigned(op),unsigned(cs),0,1);
                            auto linked=wcw::roster_playback(std::move(other),s->clips->load(link.index),builder);
                            playback=wcw::compare_roster_playback(std::move(playback),std::move(linked));
                            session.animation_label="Linked CAT (root tracks): "+session.animation_label+" / "+s->clips->move_name(link.id);
                        }
                        session.mesh=std::move(playback.mesh);
                        session.textures=std::move(playback.textures);
                        session.animation_ticks=playback.ticks;
                        session.pose_vertices=std::move(playback.pose);
                        session.animation_bounds=std::array{playback.bounds.lo,playback.bounds.hi};
                        session.animation_diagnostic=[roots=std::move(playback.root_positions)](uint32_t tick){
                            std::wstring text;
                            auto positions=roots(tick);
                            for(size_t i=0;i<positions.size();++i){
                                auto p=positions[i];
                                if(i)text+=L" / ";
                                text+=L"Root "+std::to_wstring(i+1);
                                if(p)text+=L" ("+std::to_wstring((*p)[0])+L", "+std::to_wstring((*p)[1])+L", "+std::to_wstring((*p)[2])+L")";
                                else text+=L" unavailable (held)";
                            }
                            return text;
                        };
                    }else{
                        session.mesh=std::move(model.mesh);
                        session.textures.emplace("roster",std::move(model.atlas));
                    }
                    wcw::open_model_session_window(w,std::move(session));
                }else{
                    wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;
                    d.lpstrFilter=L"Wavefront OBJ (*.obj)\0*.obj\0";d.lpstrFile=path;d.nMaxFile=32768;
                    d.lpstrDefExt=L"obj";d.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
                    if(GetSaveFileNameW(&d)){
                        wcw::export_roster_model(model,path);
                        MessageBoxW(w,L"OBJ, MTL and 256 x 256 PNG written. Candidate primary geometry and textures.",L"Roster export",MB_OK);
                    }
                }
            }else if(LOWORD(wp)==6&&HIWORD(wp)==BN_CLICKED){
                int i=selection(s->region);if(i<0||std::size_t(i)>=s->regions.size())throw std::runtime_error("Select a texture");
                export_png_dialog(w,wcw::preview_region(s->regions[i],SendMessageW(s->mirror,BM_GETCHECK,0,0)==BST_CHECKED));
            }else if(LOWORD(wp)==5&&HIWORD(wp)==BN_CLICKED){
                int i=selection(s->region);if(i<0||std::size_t(i)>=s->regions.size())throw std::runtime_error("Select a texture");
                auto im=wcw::preview_region(s->regions[i],SendMessageW(s->mirror,BM_GETCHECK,0,0)==BST_CHECKED);
                wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;d.lpstrFilter=L"Bitmap (*.bmp)\0*.bmp\0";d.lpstrFile=path;d.nMaxFile=32768;d.lpstrDefExt=L"bmp";d.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
                if(GetSaveFileNameW(&d)){
                    std::vector<std::uint8_t> bytes(54+im.pixels.size()*4);
                    auto put=[&](unsigned at,unsigned v,unsigned n){for(unsigned k=0;k<n;++k)bytes[at+k]=static_cast<std::uint8_t>(v>>(8*k));};
                    bytes[0]='B';bytes[1]='M';put(2,static_cast<unsigned>(bytes.size()),4);put(10,54,4);put(14,40,4);put(18,im.width,4);put(22,0u-im.height,4);put(26,1,2);put(28,32,2);put(34,static_cast<unsigned>(im.pixels.size()*4),4);
                    for(std::size_t k=0;k<im.pixels.size();++k){auto p=im.pixels[k];bytes[54+4*k]=p[2];bytes[55+4*k]=p[1];bytes[56+4*k]=p[0];bytes[57+4*k]=p[3];}
                    wcw::write_payload(path,bytes);
                }
            }else if(LOWORD(wp)==3&&HIWORD(wp)==CBN_SELCHANGE){
                int i=selection(s->region);if(i>=0&&std::size_t(i)<s->regions.size())SendMessageW(s->mirror,BM_SETCHECK,s->regions[i].name=="Legs back"?BST_CHECKED:BST_UNCHECKED,0);
            }
        }catch(const std::exception& e){std::string m=e.what();std::wstring t(m.begin(),m.end());MessageBoxW(w,t.c_str(),L"Roster preview error",MB_OK|MB_ICONERROR);}
        InvalidateRect(w,nullptr,TRUE);return 0;
    }
    if(msg==WM_PAINT){
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        if(s){int i=selection(s->region);if(i>=0&&std::size_t(i)<s->regions.size()){
            auto im=wcw::preview_region(s->regions[i],SendMessageW(s->mirror,BM_GETCHECK,0,0)==BST_CHECKED);
            std::vector<std::uint32_t> pixels;pixels.reserve(im.pixels.size());
            for(auto p:im.pixels)pixels.push_back(p[3]?(unsigned(p[0])<<16)|(unsigned(p[1])<<8)|p[2]:0x606060);
            BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=im.width;bi.bmiHeader.biHeight=-static_cast<LONG>(im.height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
            RECT rect{};GetClientRect(w,&rect);int scale=std::max(1,std::min((static_cast<int>(rect.right)-24)/static_cast<int>(im.width),(static_cast<int>(rect.bottom)-264)/static_cast<int>(im.height)));
            SetStretchBltMode(dc,COLORONCOLOR);StretchDIBits(dc,12,264,im.width*scale,im.height*scale,0,0,im.width,im.height,pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
        }}EndPaint(w,&ps);return 0;
    }
    if(msg==WM_SIZE){InvalidateRect(w,nullptr,TRUE);return 0;}
    if(msg==WM_NCDESTROY){delete s;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    return DefWindowProcW(w,msg,wp,lp);
}
void open_roster_preview(HWND owner){
    WNDCLASSW c{};c.lpfnWndProc=preview_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWNativeRosterPreview";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
    RegisterClassW(&c);
    auto w=CreateWindowExW(0,c.lpszClassName,L"Roster Previewer - Native",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,760,680,owner,nullptr,c.hInstance,nullptr);
    if(!w)MessageBoxW(owner,L"Cannot open preview window",L"Error",MB_OK);
}
wcw::ModelSession local_v3o_preview(const wcw::RosterResource& asset,const wcw::SkeletonTransforms& bind,bool secondary=false,const wcw::PupTexturePages* pages=nullptr){
    auto model=wcw::decodeV3O(wcw::RosterResources::decoded(asset.data));
    wcw::ModelSession session;
    for(const auto& v:model.vertices){auto p=wcw::transformVertex(bind.at(v.group),{v.local[0],v.local[1],v.local[2]});session.mesh.vertices.push_back({double(p[0]),double(p[1]),double(p[2])});}
    for(const auto& p:model.polygons){
        // PS1 quad packet order is a triangle strip, not an OBJ perimeter.
        auto triangle=[&](unsigned a,unsigned b,unsigned c){
            wcw::MeshFace f;f.group=p.secondary?"secondary diagnostic":"primary";
            std::ostringstream key;key<<std::hex<<p.tpage<<":"<<p.clut;f.material=key.str();
            if(!session.textures.contains(f.material)&&pages)session.textures.emplace(f.material,pages->decode_page(p.tpage,p.clut));
            if(!session.textures.contains(f.material)){
                // Diagnostic colours identify material pairs, not original artwork.
                unsigned h=(unsigned(p.tpage)*2654435761u)^(unsigned(p.clut)*2246822519u);
                h^=h>>16;
                session.textures.emplace(f.material,wcw::Image{1,1,{{std::uint8_t(64+(h&127)),std::uint8_t(64+((h>>8)&127)),std::uint8_t(64+((h>>16)&127)),255}}});
            }
            for(auto i:{a,b,c}){
                auto uv=session.mesh.uv.size();session.mesh.uv.push_back({pages?(p.uv[i][0]+0.5)/256.:p.uv[i][0]/255.,pages?1.-(p.uv[i][1]+0.5)/256.:1.-p.uv[i][1]/255.});
                f.corners.push_back({p.indices[i],static_cast<long long>(uv)});
            }
            session.mesh.faces.push_back(std::move(f));
        };
        if(p.secondary&&!secondary)continue; // link-dependent geometry is experimental
        triangle(0,1,2);if(p.count==4)triangle(2,1,3);
    }
    return session;
}
struct CawCatalogueState {
    wcw::SkeletonTransforms bind{};
    std::map<std::string,std::set<unsigned>> owners;
    std::map<std::string,std::set<unsigned>> costumeSlots;
    std::vector<wcw::RosterResource> assets;
    std::vector<std::string> visible;
    std::vector<const wcw::RosterResource*> exact;
    std::optional<wcw::Image> image;
    HWND info{};
    std::vector<wcw::CawMenuEntry> entries;
    HWND category{},list{};
    std::vector<std::string> categories;
};
void refresh_caw_catalogue(CawCatalogueState& s){
    SendMessageW(s.list,LB_RESETCONTENT,0,0);
    s.visible.clear();s.exact.clear();s.image.reset();
    int cat=selection(s.category);
    auto add=[&](const std::string& line,const std::string& candidate,const wcw::RosterResource* exact){s.visible.push_back(candidate);s.exact.push_back(exact);std::wstring w(line.begin(),line.end());SendMessageW(s.list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(w.c_str()));};
    std::set<std::string> candidates;
    for(const auto& e:s.entries){
        
        auto line=e.category+" | "+std::to_string(e.ordinal)+" | "+e.name;
        std::string candidate;
        auto family=wcw::cawCandidateFamily(e.category);
        if(!family.empty() && e.ordinal>0 && e.ordinal<=255){
            std::ostringstream f;f<<family<<std::hex<<std::setw(2)<<std::setfill('0')<<e.ordinal<<".pup";
            candidate=f.str();candidates.insert(candidate);
            auto count=std::count_if(s.assets.begin(),s.assets.end(),[&](const auto& a){return a.name==candidate;});
            line+=" | Candidate: "+candidate+" ("+std::to_string(count)+" found)";
        }else line+=" | No candidate assigned";
        if(cat==0||(cat>0&&cat<=int(s.categories.size())&&e.category==s.categories.at(cat-1)))add(line,candidate,nullptr);
    }
    if(cat>int(s.categories.size())){
        int mode=cat-int(s.categories.size());
        for(const auto& a:s.assets){
            auto key=std::string(reinterpret_cast<const char*>(a.data.data()),a.data.size());
            auto it=s.owners.find(key);size_t count=it==s.owners.end()?0:it->second.size();
            if(mode==2&&candidates.contains(a.name))continue;
            if(mode==3&&count<2)continue;
            if(mode==4&&count!=1)continue;
            if(mode==5&&(!a.path.starts_with("CAW_PSX.BIG/")||count))continue;
            auto line=a.path+" | "+std::to_string(count)+" roster owners (exact stored bytes)";
            if(count)for(auto id:it->second){std::wstring n=wcw::roster_names[id];line+=" | "+std::string(n.begin(),n.end());}
            add(line,a.name,&a);
        }
    }
    SetWindowTextW(s.info,L"Select a resource to preview."); 
}
LRESULT CALLBACK caw_catalogue_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto s=reinterpret_cast<CawCatalogueState*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_CREATE){
        auto source=static_cast<CawCatalogueState*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        s=new CawCatalogueState(std::move(*source));
        SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));
        s->category=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,12,12,340,300,1);
        SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"All categories"));
        for(const auto& e:s->entries){
            if(std::find(s->categories.begin(),s->categories.end(),e.category)!=s->categories.end())continue;
            s->categories.push_back(e.category);std::wstring n(e.category.begin(),e.category.end());
            SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n.c_str()));
        }
        SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"All archive resources"));
        SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"No candidate menu match"));
        SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Shared by multiple roster wrestlers"));
        SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"One roster wrestler"));
        SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"CAW_PSX: no exact roster match"));
        SendMessageW(s->category,CB_SETCURSEL,0,0);
        control(w,L"STATIC",L"Original names and provisional filenames (not verified associations).",0,12,45,650,24);
        control(w,L"BUTTON",L"Preview 2D / 3D",WS_TABSTOP,365,12,145,28,2);
        control(w,L"BUTTON",L"Export PNG",WS_TABSTOP,520,12,110,28,3);
        control(w,L"BUTTON",L"V3O info",WS_TABSTOP,520,43,110,28,4);
        s->info=control(w,L"STATIC",L"Four-archive resource lookup",0,12,75,650,25);
        s->list=control(w,L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|WS_HSCROLL|WS_TABSTOP,12,105,650,250);
        SendMessageW(s->list,LB_SETHORIZONTALEXTENT,1400,0);
        refresh_caw_catalogue(*s);return 0;
    }
    if(msg==WM_COMMAND&&s&&LOWORD(wp)==1&&HIWORD(wp)==CBN_SELCHANGE){refresh_caw_catalogue(*s);InvalidateRect(w,nullptr,TRUE);return 0;}
    if(msg==WM_SIZE&&s){MoveWindow(s->list,12,105,std::max(1,int(LOWORD(lp))-24),std::max(1,int(HIWORD(lp))/2-105),TRUE);InvalidateRect(w,nullptr,TRUE);return 0;}
    if(msg==WM_COMMAND&&s&&HIWORD(wp)==BN_CLICKED){
        try{
            if(LOWORD(wp)==2||LOWORD(wp)==4){
                s->image.reset();auto i=SendMessageW(s->list,LB_GETCURSEL,0,0);
                if(i==LB_ERR)throw std::runtime_error("Select a candidate");
                auto name=s->visible.at(i);const wcw::RosterResource* found=s->exact.at(i);
                if(!found)for(const auto& a:s->assets)if(a.name==name){if(found&&found->data!=a.data)throw std::runtime_error("Conflicting candidate files");found=&a;}
                if(!found)throw std::runtime_error("Candidate not found in indexed archives");
                if(LOWORD(wp)==4){
                    if(!found->name.ends_with(".v3o"))throw std::runtime_error("Select a V3O model");
                    auto model=wcw::decodeV3O(wcw::RosterResources::decoded(found->data));
                    struct MaterialStats{unsigned primary=0,secondary=0,umin=255,vmin=255,umax=0,vmax=0;std::set<unsigned> groups;};
                    std::map<std::pair<unsigned,unsigned>,MaterialStats> counts;
                    for(const auto& p:model.polygons){
                        auto& n=counts[{p.tpage,p.clut}];++(p.secondary?n.secondary:n.primary);
                        for(unsigned i=0;i<p.count;++i){
                            unsigned u=p.uv[i][0],v=p.uv[i][1];
                            n.umin=std::min(n.umin,u);n.umax=std::max(n.umax,u);
                            n.vmin=std::min(n.vmin,v);n.vmax=std::max(n.vmax,v);
                            n.groups.insert(model.vertices.at(p.indices[i]).group);
                        }
                    }
                    std::ostringstream report;report<<found->path<<"\nVertices: "<<model.vertices.size()<<"\nPage / CLUT : primary / secondary | UV bounds | groups\n";
                    for(const auto& [key,n]:counts){
                        report<<std::hex<<key.first<<" / "<<key.second<<std::dec<<" : "<<n.primary<<" / "<<n.secondary<<" | U "<<n.umin<<"-"<<n.umax<<" V "<<n.vmin<<"-"<<n.vmax<<" | ";
                        for(auto g:n.groups)report<<g<<" ";
                        report<<"\n";
                    }
                    MessageBoxA(w,report.str().c_str(),"Original V3O material references",MB_OK);
                }else if(found->name.ends_with(".v3o")){
                    SetWindowTextW(s->info,L"Diagnostic 3D: candidate bind pose, false colours by page / CLUT (T toggles)");
                    auto choice=MessageBoxW(w,L"Include experimental secondary polygons?\nYes: all decoded polygons (link semantics unverified).\nNo: primary polygons only.",L"V3O diagnostic geometry",MB_YESNOCANCEL|MB_ICONQUESTION);
                    if(choice!=IDCANCEL){
                        auto textureChoice=MessageBoxW(w,L"Use a raw 1 MiB PS1 VRAM capture for reference textures?\nYes: select capture. No: diagnostic colours.",L"Reference textures",MB_YESNOCANCEL|MB_ICONQUESTION);
                        if(textureChoice==IDYES){
                            auto raw=read_database(w,1048576);
                            if(!raw.empty()){
                                auto pages=wcw::captured_texture_pages(raw);
                                wcw::open_model_session_window(w,local_v3o_preview(*found,s->bind,choice==IDYES,&pages));
                            }
                        }else if(textureChoice==IDNO)wcw::open_model_session_window(w,local_v3o_preview(*found,s->bind,choice==IDYES));
                    }
                }else{
                    s->image=wcw::asset_preview(found->data);std::wstring p(found->path.begin(),found->path.end());SetWindowTextW(s->info,p.c_str());
                }
            }else if(LOWORD(wp)==3&&s->image)export_png_dialog(w,*s->image);
        }catch(const std::exception& e){MessageBoxA(w,e.what(),"CAW preview",MB_OK|MB_ICONERROR);}
        InvalidateRect(w,nullptr,TRUE);return 0;
    }
    if(msg==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);if(s&&s->image){
        auto& im=*s->image;std::vector<std::uint32_t> pixels;for(auto p:im.pixels)pixels.push_back(p[3]?(unsigned(p[0])<<16)|(unsigned(p[1])<<8)|p[2]:0x606060);
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=im.width;bi.bmiHeader.biHeight=-int(im.height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        RECT r{};GetClientRect(w,&r);int y=r.bottom/2+8;int scale=std::max(1,std::min((int(r.right)-24)/int(im.width),(int(r.bottom)-y-8)/int(im.height)));StretchDIBits(dc,12,y,im.width*scale,im.height*scale,0,0,im.width,im.height,pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
    }EndPaint(w,&ps);return 0;}
    if(msg==WM_NCDESTROY){delete s;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    return DefWindowProcW(w,msg,wp,lp);
}
void open_caw_catalogue(HWND owner,const std::vector<wcw::CawMenuEntry>& names,const wcw::PSXDisc& disc){
    CawCatalogueState source;source.entries=names;wcw::RosterResources resources(disc);
    const auto& exe=resources.archive("SLUS_012.74");
    if(exe.size()<0x7B7A0+16384||std::string(exe.begin(),exe.begin()+8)!="PS-X EXE")throw std::runtime_error("Unsupported original executable");
    wcw::TrigTable trig{};size_t offset=0x7B7A0;
    for(auto& pair:trig)for(auto& v:pair){int n=exe[offset]+256*exe[offset+1];offset+=2;v=static_cast<int16_t>(n>=32768?n-65536:n);if(v<-4096||v>4096)throw std::runtime_error("Invalid original trig table");}
    if(trig[0]!=std::array<int16_t,2>{0,4096}||trig[1024]!=std::array<int16_t,2>{4096,0}||trig[2048]!=std::array<int16_t,2>{0,-4096}||trig[3072]!=std::array<int16_t,2>{-4096,0})throw std::runtime_error("Unsupported trig table");
    auto base=wcw::originalBaseRotations(trig);
    source.bind=wcw::staticBindTransforms(base,{base[26],{0,0,0}});
    auto walk=[&](auto&& self,std::span<const std::uint8_t> bytes,const std::string& path,unsigned depth)->void{
        if(depth>16)throw std::runtime_error("Archive nesting limit");
        for(auto& r:wcw::RosterResources::members(bytes,path)){
            if(r.name.ends_with(".big"))self(self,r.data,r.path,depth+1);
            else source.assets.push_back(std::move(r));
        }
    };
    for(auto archive:{"CAW_PSX.BIG","CAW_DATA.BIG","COSTUMES.BIG","MOD3D.BIG"})walk(walk,resources.archive(archive),archive,0);
    for(const auto& a:source.assets){
        if(!a.path.starts_with("COSTUMES.BIG/")||!a.name.ends_with(".pup"))continue;
        auto p=a.path.find("costu");if(p==std::string::npos||p+8>a.path.size())continue;
        auto digits=a.path.substr(p+5,3);if(digits.find_first_not_of("0123456789")!=std::string::npos)continue;
        unsigned id=std::stoul(digits);if(id/10>=64||id%10>=4)continue;
        auto key=std::string(reinterpret_cast<const char*>(a.data.data()),a.data.size());
        source.owners[key].insert(id/10);source.costumeSlots[key].insert(id);
    }
    WNDCLASSW c{};c.lpfnWndProc=caw_catalogue_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWNativeCawCatalogue";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
    RegisterClassW(&c);
    if(!CreateWindowExW(0,c.lpszClassName,L"Original CAW catalogue",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,700,600,owner,nullptr,c.hInstance,&source))throw std::runtime_error("Cannot open CAW catalogue");
}
struct AssetsState {
    std::unique_ptr<wcw::PSXDisc> disc;
    std::unique_ptr<wcw::AssetBrowser> browser;
    std::vector<std::string> files;
    bool listing=true;
    HWND list{},info{},index{},palette{};
    std::optional<wcw::Image> image;
};
void assets_refresh(AssetsState& s){
    SendMessageW(s.list,LB_RESETCONTENT,0,0);s.image.reset();
    auto add=[&](const std::string& n){std::wstring t(n.begin(),n.end());SendMessageW(s.list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(t.c_str()));};
    if(s.listing){for(auto& n:s.files)add(n);SetWindowTextW(s.info,L"Disc files");}
    else {auto& n=s.browser->current();for(auto& child:n.children)add(child.name);
        auto t=s.browser->path()+" | "+std::to_string(n.original.size())+" bytes | "+n.method+(n.provisional?" (provisional)":"")+" "+n.error;
        std::wstring w(t.begin(),t.end());SetWindowTextW(s.info,w.c_str());}
}
LRESULT CALLBACK assets_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto s=reinterpret_cast<AssetsState*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_CREATE){
        s=new AssetsState;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));
        control(w,L"BUTTON",L"Open disc...",WS_TABSTOP,12,12,110,28,1);
        control(w,L"BUTTON",L"Open selected",WS_TABSTOP,130,12,120,28,2);
        control(w,L"BUTTON",L"Up",WS_TABSTOP,258,12,60,28,3);
        control(w,L"BUTTON",L"Export resource",WS_TABSTOP,326,12,140,28,4);
        control(w,L"BUTTON",L"Preview current",WS_TABSTOP,474,12,140,28,5);
        control(w,L"BUTTON",L"Export PNG...",WS_TABSTOP,200,78,140,28,8);
        control(w,L"BUTTON",L"CAW names...",WS_TABSTOP,350,78,140,28,9);
        control(w,L"BUTTON",L"Export CAW names",WS_TABSTOP,500,78,160,28,10);
        control(w,L"BUTTON",L"Extract nested tree...",WS_TABSTOP,12,78,180,28,7);
        control(w,L"STATIC",L"Image",0,625,16,45,22);
        s->index=control(w,L"EDIT",L"0",WS_BORDER|ES_NUMBER,672,12,55,26);
        control(w,L"STATIC",L"Palette",0,735,16,55,22);
        s->palette=control(w,L"EDIT",L"0",WS_BORDER|ES_NUMBER,792,12,55,26);
        s->info=control(w,L"STATIC",L"Open a disc image.",0,12,45,850,30);
        s->list=control(w,L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|WS_HSCROLL|LBS_NOTIFY|WS_TABSTOP,12,110,340,500,6);
        return 0;
    }
    if(msg==WM_COMMAND&&s){
        try{
            auto id=LOWORD(wp);
            if(id==1&&HIWORD(wp)==BN_CLICKED){
                wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;d.lpstrFilter=L"Disc images\0*.bin;*.cue;*.iso\0";d.lpstrFile=path;d.nMaxFile=32768;d.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
                if(GetOpenFileNameW(&d)){auto disc=std::make_unique<wcw::PSXDisc>(path);auto browser=std::make_unique<wcw::AssetBrowser>(*disc);s->browser=std::move(browser);s->disc=std::move(disc);s->files=s->browser->files();s->listing=true;assets_refresh(*s);}
            }else if((id==9||id==10)&&HIWORD(wp)==BN_CLICKED){
                if(!s->disc)throw std::runtime_error("Open disc first");
                std::vector<wcw::CawMenuEntry> names;
                for(const auto& entry:s->disc->entries){const auto& n=entry.first;if(n=="FLUFF.OVR"||(n.size()>10&&n.substr(n.size()-10)=="/FLUFF.OVR")){names=wcw::decodeCawMenuNames(s->disc->read(n));break;}}
                if(names.empty())throw std::runtime_error("CAW menu names unavailable");
                if(id==9){open_caw_catalogue(w,names,*s->disc);return 0;}
                wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;d.lpstrTitle=L"Export original CAW menu catalogue";d.lpstrFilter=L"Tab-separated text (*.tsv)\0*.tsv\0";d.lpstrFile=path;d.nMaxFile=32768;d.lpstrDefExt=L"tsv";d.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT;
                if(GetSaveFileNameW(&d)){
                    std::string out="Category\tMenu ordinal\tOriginal name\r\n";
                    for(const auto& n:names)out+=n.category+"\t"+std::to_string(n.ordinal)+"\t"+n.name+"\r\n";
                    wcw::write_payload(path,std::vector<std::uint8_t>(out.begin(),out.end()));
                }
            }else if((id==2&&HIWORD(wp)==BN_CLICKED)||(id==6&&HIWORD(wp)==LBN_DBLCLK)){
                if(!s->browser)throw std::runtime_error("Open disc first");
                auto i=SendMessageW(s->list,LB_GETCURSEL,0,0);if(i==LB_ERR)throw std::runtime_error("Select a resource");
                if(s->listing){s->browser->open(s->files.at(i));s->listing=false;}else s->browser->enter(i);
                assets_refresh(*s);
            }else if(id==3&&s->browser&&!s->listing){if(!s->browser->up())s->listing=true;assets_refresh(*s);}
            else if(id==5&&s->browser&&!s->listing){
                wchar_t a[16]{},b[16]{};GetWindowTextW(s->index,a,16);GetWindowTextW(s->palette,b,16);
                s->image=s->browser->preview(static_cast<unsigned>(std::stoul(a)),static_cast<unsigned>(std::stoul(b)));
            }else if(id==8&&HIWORD(wp)==BN_CLICKED){if(!s->image)throw std::runtime_error("Preview an image first");export_png_dialog(w,*s->image);
            }else if(id==7&&s->browser&&!s->listing){
                wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;d.lpstrTitle=L"Enter a new extraction folder name";d.lpstrFilter=L"All files\0*.*\0";d.lpstrFile=path;d.nMaxFile=32768;d.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
                if(GetSaveFileNameW(&d)){
                    wcw::export_resource_tree(s->browser->current(),std::filesystem::path(path));
                    MessageBoxW(w,L"Resource tree exported. Check metadata for provisional decoders or errors.",L"Extraction complete",MB_OK);
                }
            }else if(id==4&&s->browser&&!s->listing){
                wchar_t path[32768]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=w;d.lpstrFilter=L"All files\0*.*\0";d.lpstrFile=path;d.nMaxFile=32768;d.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
                if(GetSaveFileNameW(&d))wcw::write_payload(path,s->browser->current().original);
            }
        }catch(const std::exception& e){std::string m=e.what();std::wstring t(m.begin(),m.end());MessageBoxW(w,t.c_str(),L"Asset browser",MB_OK|MB_ICONERROR);}
        InvalidateRect(w,nullptr,TRUE);return 0;
    }
    if(msg==WM_SIZE){if(s)MoveWindow(s->list,12,110,340,std::max(1,int(HIWORD(lp))-122),TRUE);InvalidateRect(w,nullptr,TRUE);return 0;}
    if(msg==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        if(s&&s->image){auto& im=*s->image;std::vector<std::uint32_t> pixels;for(auto p:im.pixels)pixels.push_back(p[3]?(unsigned(p[0])<<16)|(unsigned(p[1])<<8)|p[2]:0x606060);
            BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=im.width;bi.bmiHeader.biHeight=-static_cast<LONG>(im.height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
            RECT r{};GetClientRect(w,&r);auto scale=std::min(double(std::max(1,int(r.right)-376))/im.width,double(std::max(1,int(r.bottom)-122))/im.height);
            SetStretchBltMode(dc,COLORONCOLOR);StretchDIBits(dc,364,110,std::max(1,int(im.width*scale)),std::max(1,int(im.height*scale)),0,0,im.width,im.height,pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
        }EndPaint(w,&ps);return 0;}
    if(msg==WM_NCDESTROY){delete s;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    return DefWindowProcW(w,msg,wp,lp);
}
void open_assets(HWND owner){
    WNDCLASSW c{};c.lpfnWndProc=assets_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWNativeAssets";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);RegisterClassW(&c);
    CreateWindowExW(0,c.lpszClassName,L"Game Assets - Native",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,940,700,owner,nullptr,c.hInstance,nullptr);
}
struct HexState {HWND list{},offset{},value{},detail{},jump{},colour{},category{},legend[13]{};std::optional<wcw::Save> snapshot;WNDPROC original{};std::size_t selected=0x204;};
const wchar_t* hex_categories[]={L"Header",L"Icon",L"CRC",L"Settings",L"Unlocks",L"Scores",L"Progression?",L"Identity",L"Appearance",L"Moveset",L"Attributes",L"Unknown",L"Padding?"};
constexpr unsigned hex_colours[]={0x475569,0x7e22ce,0xb91c1c,0x854d0e,0x15803d,0xc2410c,0x0f766e,0x1d4ed8,0xbe185d,0x4338ca,0x4d7c0f,0x737373,0x64748b};
void hex_detail(HexState& s,std::size_t o){
    if(!loaded||o>=loaded->size())return;
    auto f=wcw::hex_field(o);std::wostringstream d;d<<std::uppercase<<std::hex<<L"0x"<<o<<L" | "<<f.category<<L": "<<f.name<<L" | 0x"<<f.start<<L"-0x"<<f.end-1<<L" | Original "<<unsigned(baseline?(*baseline)[o]:(*loaded)[o])<<L" | Current "<<unsigned((*loaded)[o]);
    SetWindowTextW(s.detail,d.str().c_str());
}
void hex_select(HexState& s,std::size_t o){
    if(!loaded||o>=loaded->size())return;s.selected=o;wchar_t t[16];swprintf_s(t,L"%04X",unsigned(o));SetWindowTextW(s.offset,t);swprintf_s(t,L"%02X",unsigned((*loaded)[o]));SetWindowTextW(s.value,t);hex_detail(s,o);InvalidateRect(s.list,nullptr,FALSE);
}
LRESULT CALLBACK hex_list_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto s=reinterpret_cast<HexState*>(GetWindowLongPtrW(GetParent(w),GWLP_USERDATA));
    if(!s||!s->original)return DefWindowProcW(w,msg,wp,lp);
    if(msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN){
        auto hit=SendMessageW(w,LB_ITEMFROMPOINT,0,lp);
        if(!HIWORD(hit)&&LOWORD(hit)<1024){
            auto dc=GetDC(w);auto old=SelectObject(dc,hex_font);TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);SelectObject(dc,old);ReleaseDC(w,dc);
            RECT rr{};SendMessageW(w,LB_GETITEMRECT,LOWORD(hit),reinterpret_cast<LPARAM>(&rr));
            int x=static_cast<short>(LOWORD(lp))-rr.left-3;
            if(tm.tmAveCharWidth>0&&x>=0){int col=x/tm.tmAveCharWidth,j=-1;if(col>=6&&col<54&&(col-6)%3<2)j=(col-6)/3;else if(col>=56&&col<72)j=col-56;
                if(j>=0){auto o=std::size_t(LOWORD(hit))*16+j;if(msg==WM_MOUSEMOVE)hex_detail(*s,o);else{auto result=CallWindowProcW(s->original,w,msg,wp,lp);hex_select(*s,o);return result;}}
            }
        }
    }
    return CallWindowProcW(s->original,w,msg,wp,lp);
}
void hex_refresh(HexState& s){
    if(!loaded)return;
    auto top=SendMessageW(s.list,LB_GETTOPINDEX,0,0);
    SendMessageW(s.list,WM_SETREDRAW,FALSE,0);SendMessageW(s.list,LB_RESETCONTENT,0,0);
    for(unsigned i=0;i<loaded->size();i+=16){
        std::wostringstream t;t<<std::uppercase<<std::hex<<std::setfill(L'0')<<std::setw(4)<<i<<L"  ";
        bool changed=false;
        for(unsigned j=0;j<16;++j){t<<std::setw(2)<<unsigned((*loaded)[i+j])<<L' ';changed|=baseline&&(*baseline)[i+j]!=(*loaded)[i+j];}
        t<<L"  ";for(unsigned j=0;j<16;++j){auto v=(*loaded)[i+j];t<<wchar_t(v>=32&&v<127?v:'.');}
        if(changed)t<<L"  *";
        auto line=t.str();SendMessageW(s.list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.c_str()));
    }
    SendMessageW(s.list,LB_SETTOPINDEX,top,0);SendMessageW(s.list,WM_SETREDRAW,TRUE,0);InvalidateRect(s.list,nullptr,TRUE);
}
LRESULT CALLBACK hex_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto s=reinterpret_cast<HexState*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_CREATE){
        s=new HexState;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));
        control(w,L"STATIC",L"Offset (hex)",0,12,12,90,24);
        s->offset=control(w,L"EDIT",L"0204",WS_BORDER|WS_TABSTOP,105,12,85,25);
        control(w,L"STATIC",L"Byte (hex)",0,200,12,80,24);
        s->value=control(w,L"EDIT",L"00",WS_BORDER|WS_TABSTOP,285,12,65,25);
        control(w,L"BUTTON",L"Inspect",WS_TABSTOP,360,12,90,25,1);
        control(w,L"BUTTON",L"Apply byte",WS_TABSTOP,460,12,100,25,2);
        s->detail=control(w,L"STATIC",L"* = modified row. Header and CRC bytes protected.",0,12,45,760,28);
        s->list=control(w,L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|WS_HSCROLL|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|WS_TABSTOP,12,168,780,500,3);
        s->jump=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,570,12,210,300,4);
        for(auto n:{L"Header",L"Audio settings",L"Unlock flags",L"Progression mask",L"Hall of Champions",L"Progression table",L"Packed state"})SendMessageW(s->jump,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));
        for(int i=1;i<=8;++i){auto n=L"CAW "+std::to_wstring(i);SendMessageW(s->jump,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n.c_str()));}
        s->colour=control(w,L"BUTTON",L"Colour hex",BS_AUTOCHECKBOX|WS_TABSTOP,12,75,140,28,5);
        SendMessageW(s->colour,BM_SETCHECK,BST_CHECKED,0);
        s->category=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,130,75,220,300,6);
        for(auto n:{L"All categories",L"Header",L"Icon",L"CRC",L"Settings",L"Unlocks",L"Scores",L"Progression?",L"Identity",L"Appearance",L"Moveset",L"Attributes",L"Unknown",L"Padding?"})SendMessageW(s->category,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));
        SendMessageW(s->category,CB_SETCURSEL,0,0);
        ShowWindow(s->category,SW_HIDE);
        for(int i=0;i<13;++i){s->legend[i]=control(w,L"BUTTON",hex_categories[i],BS_AUTOCHECKBOX|WS_TABSTOP,12+(i%7)*150,104+(i/7)*30,146,28,30+i);SendMessageW(s->legend[i],BM_SETCHECK,BST_CHECKED,0);}
        s->snapshot=loaded;SetTimer(w,1,300,nullptr);
        s->original=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(s->list,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(hex_list_proc)));
        SendMessageW(s->list,WM_SETFONT,reinterpret_cast<WPARAM>(hex_font),TRUE);hex_refresh(*s);return 0;
    }
    if(msg==WM_MEASUREITEM){auto m=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);if(m->CtlID==3){m->itemHeight=20;return TRUE;}}
    if(msg==WM_DRAWITEM&&loaded){
        auto d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if(d->CtlID==3&&d->itemID!=UINT(-1)&&d->itemID<1024){
            auto dc=d->hDC;auto old=SelectObject(dc,hex_font);SetBkMode(dc,TRANSPARENT);
            FillRect(dc,&d->rcItem,GetSysColorBrush(COLOR_WINDOW));
            TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);int cw=tm.tmAveCharWidth,x=d->rcItem.left+3,y=d->rcItem.top+2;
            unsigned o=d->itemID*16;wchar_t t[16];swprintf_s(t,L"%04X",o);SetTextColor(dc,RGB(80,80,80));TextOutW(dc,x,y,t,4);
            for(unsigned j=0;j<16;++j){auto f=wcw::hex_field(o+j);auto rgb=f.rgb;if(s){wchar_t cat[64]{};GetWindowTextW(s->category,cat,64);if(SendMessageW(s->colour,BM_GETCHECK,0,0)!=BST_CHECKED||(selection(s->category)>0&&std::wstring(cat)!=f.category))rgb=0x333333;}if(s)for(int k=0;k<13;++k)if(std::wstring(f.category)==hex_categories[k]&&SendMessageW(s->legend[k],BM_GETCHECK,0,0)!=BST_CHECKED)rgb=0x333333;auto v=(*loaded)[o+j];int bx=x+(6+3*j)*cw;
                if(s){auto selected=wcw::hex_field(s->selected);if(o+j>=selected.start&&o+j<selected.end){RECT b{bx,y,bx+2*cw,y+tm.tmHeight};auto brush=CreateSolidBrush(RGB(205,230,255));FillRect(dc,&b,brush);DeleteObject(brush);}}
                if(baseline&&(*baseline)[o+j]!=v){RECT b{bx,y,bx+2*cw,y+tm.tmHeight};auto brush=CreateSolidBrush(RGB(255,225,140));FillRect(dc,&b,brush);DeleteObject(brush);}
                SetTextColor(dc,RGB((rgb>>16)&255,(rgb>>8)&255,rgb&255));swprintf_s(t,L"%02X",unsigned(v));TextOutW(dc,bx,y,t,2);
                wchar_t ch=v>=32&&v<127?wchar_t(v):L'.';TextOutW(dc,x+(56+j)*cw,y,&ch,1);
            }
            if(d->itemState&ODS_SELECTED)DrawFocusRect(dc,&d->rcItem);SelectObject(dc,old);return TRUE;
        }
    }
    if(msg==WM_COMMAND&&s&&loaded){
        try{
            auto id=LOWORD(wp);
            if(id==5||id==6||(id>=30&&id<43)){InvalidateRect(s->list,nullptr,FALSE);return 0;}
            if(id==4&&HIWORD(wp)==CBN_SELCHANGE){int i=selection(s->jump);constexpr unsigned targets[]={0,0x200,0x280,0x298,0x2a0,0x3be,0x478};if(i>=0&&i<15){auto o=i<7?targets[i]:0x504+(i-7)*0x398;hex_select(*s,o);SendMessageW(s->list,LB_SETTOPINDEX,o/16,0);}return 0;}
            if(id==3&&HIWORD(wp)==LBN_SELCHANGE){auto i=SendMessageW(s->list,LB_GETCURSEL,0,0);if(i!=LB_ERR){wchar_t t[16];swprintf_s(t,L"%04X",unsigned(i)*16);SetWindowTextW(s->offset,t);}}
            if(id==1||id==2||id==3){
                auto parse=[](HWND h){wchar_t t[32]{};GetWindowTextW(h,t,32);std::size_t n=0;auto v=std::stoul(t,&n,16);if(n!=std::wstring(t).size())throw std::runtime_error("Invalid hex");return v;};
                auto o=parse(s->offset);if(o>=loaded->size())throw std::runtime_error("Offset outside save");
                if(id==2){auto v=parse(s->value);wcw::set_hex_byte(*loaded,o,v);dirty=true;s->snapshot=loaded;hex_refresh(*s);refresh_caw();for(int i=0;i<4;++i)SendMessageW(volumes[i],CB_SETCURSEL,(*loaded)[0x208+i]<=16?(*loaded)[0x208+i]:-1,0);for(int i=0;i<2;++i)SendMessageW(options[i],BM_SETCHECK,((*loaded)[0x20c]&(1<<i))?BST_CHECKED:BST_UNCHECKED,0);int bi=selection(bonus);if(bi>=0&&bi<63)SendMessageW(bonus_value,CB_SETCURSEL,(*loaded)[0x439+bi],0);SetWindowTextW(status,L"Hex edit in memory. Export to retain changes.");}
                wchar_t t[16];swprintf_s(t,L"%02X",unsigned((*loaded)[o]));SetWindowTextW(s->value,t);
                std::wostringstream d;d<<L"Offset 0x"<<std::hex<<o<<L" | "<<(wcw::editable(o)?L"Editable":L"Protected")<<L" | Original: "<<unsigned(baseline?(*baseline)[o]:(*loaded)[o])<<L" | Current: "<<unsigned((*loaded)[o]);
                s->selected=o;InvalidateRect(s->list,nullptr,FALSE);
                auto f=wcw::hex_field(o);d<<L" | "<<f.category<<L": "<<f.name<<L" [0x"<<f.start<<L"-0x"<<f.end-1<<L"]";
                SetWindowTextW(s->detail,d.str().c_str());SendMessageW(s->list,LB_SETTOPINDEX,o/16,0);
            }
        }catch(const std::exception&){MessageBoxW(w,L"Invalid hexadecimal value or protected offset.",L"Hex editor",MB_OK|MB_ICONERROR);}return 0;
    }
    if(msg==WM_TIMER&&s&&wp==1){if(s->snapshot!=loaded){s->snapshot=loaded;hex_refresh(*s);hex_detail(*s,s->selected);}return 0;}
    if(msg==WM_CTLCOLORSTATIC){SetBkMode(reinterpret_cast<HDC>(wp),TRANSPARENT);return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));}
    if(msg==WM_CTLCOLORBTN&&s){int id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));if(id>=30&&id<43){auto rgb=hex_colours[id-30];SetTextColor(reinterpret_cast<HDC>(wp),RGB((rgb>>16)&255,(rgb>>8)&255,rgb&255));SetBkMode(reinterpret_cast<HDC>(wp),TRANSPARENT);return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));}}
    if(msg==WM_SIZE&&s){int cell=std::max(110,(int(LOWORD(lp))-24)/7);for(int i=0;i<13;++i)MoveWindow(s->legend[i],12+(i%7)*cell,104+(i/7)*30,cell-2,28,TRUE);MoveWindow(s->list,12,168,std::max(1,int(LOWORD(lp))-24),std::max(1,int(HIWORD(lp))-180),TRUE);return 0;}
    if(msg==WM_NCDESTROY){KillTimer(w,1);delete s;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    return DefWindowProcW(w,msg,wp,lp);
}
void open_hex(HWND owner){
    if(!loaded){MessageBoxW(owner,L"Open a save first.",L"Hex editor",MB_OK);return;}
    WNDCLASSW c{};c.lpfnWndProc=hex_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWNativeHex";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);RegisterClassW(&c);
    CreateWindowExW(0,c.lpszClassName,L"Hex editor - Native",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,850,700,owner,nullptr,c.hInstance,nullptr);
}
HWND dashboard{},editor{},embedded_hex{},dashboard_meta{},dashboard_status{},dashboard_icon{};
WNDPROC dashboard_icon_original{};
HWND icon_filter_dialog{};
constexpr int icon_filter_button_id=530;
constexpr RECT prototype_icon_rect{1080,8,1144,72};
RECT filter_preview_rect{14,18,142,146};
HFONT filter_compact_font{};

void paint_save_icon(HDC dc,const RECT& rect,wcw::TextureFilter filter) {
    FillRect(dc,&rect,GetSysColorBrush(COLOR_WINDOW));
    if(!loaded || rect.right<=rect.left || rect.bottom<=rect.top)return;
    const auto frames=wcw::save_icons(*loaded);
    if(frames.empty())return;
    const auto& frame=frames[icon_frame%frames.size()];
    const auto bg=GetSysColor(COLOR_WINDOW);
    const wcw::Pixel background{GetRValue(bg),GetGValue(bg),GetBValue(bg),255};
    const int width=rect.right-rect.left,height=rect.bottom-rect.top;
    // Scale once in the CPU renderer and display 1:1; GDI must not apply
    // another interpolation that would obscure the selected mode.
    auto pixels=wcw::render_save_icon(frame,width,height,filter,background);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=width;
    bi.bmiHeader.biHeight=-height;bi.bmiHeader.biPlanes=1;
    bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    SetDIBitsToDevice(dc,rect.left,rect.top,width,height,0,0,0,height,
        pixels.data(),&bi,DIB_RGB_COLORS);
}
void refresh_icon_views() {
    if(IsWindow(dashboard_icon))InvalidateRect(dashboard_icon,nullptr,FALSE);
    if(IsWindow(editor)&&IsWindowVisible(editor))InvalidateRect(editor,&prototype_icon_rect,FALSE);
    if(IsWindow(icon_filter_dialog))InvalidateRect(icon_filter_dialog,&filter_preview_rect,FALSE);
}
LRESULT CALLBACK dashboard_icon_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_PAINT){
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);RECT rect{};GetClientRect(w,&rect);
        paint_save_icon(dc,rect,icon_display_filter);EndPaint(w,&ps);return 0;
    }
    return CallWindowProcW(dashboard_icon_original,w,msg,wp,lp);
}
INT_PTR CALLBACK save_icon_filter_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    constexpr int first=810,last=812;
    if(msg==WM_INITDIALOG) {
        icon_filter_dialog=w;
        SetWindowTextW(w,L"Save Icon Filtering");
        using Layout=wcw::IconFilterLayout;
        RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
        const int scale=Layout::fit_percent(work.right-work.left,work.bottom-work.top);
        RECT r{0,0,Layout::px(Layout::width,scale),Layout::px(Layout::height,scale)};
        AdjustWindowRectEx(&r,static_cast<DWORD>(GetWindowLongPtrW(w,GWL_STYLE)),FALSE,
            static_cast<DWORD>(GetWindowLongPtrW(w,GWL_EXSTYLE)));
        const int width=r.right-r.left,height=r.bottom-r.top;
        SetWindowPos(w,nullptr,work.left+std::max(0L,(work.right-work.left-width)/2),
            work.top+std::max(0L,(work.bottom-work.top-height)/2),width,height,SWP_NOZORDER);
        if(scale<100)filter_compact_font=CreateFontW(-std::max(8,Layout::px(15,scale)),0,0,0,
            FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        auto add=[&](const wchar_t* cls,const wchar_t* label,DWORD style,wcw::IconFilterBox box,int id=0){
            auto b=Layout::scaled(box,scale);
            auto h=control(w,cls,label,style,b.x,b.y,b.w,b.h,id);
            if(h&&filter_compact_font)SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(filter_compact_font),TRUE);
            return h;
        };
        const auto preview=Layout::scaled(Layout::preview,scale);
        filter_preview_rect={preview.x,preview.y,preview.x+preview.w,preview.y+preview.h};
        add(L"BUTTON",L"Texture filtering",BS_GROUPBOX,Layout::group);
        for(int n=0;n<3;++n) {
            auto name=wcw::texture_filter_name(wcw::texture_filter_from(n));
            add(L"BUTTON",name,BS_AUTORADIOBUTTON|(n==0?WS_GROUP|WS_TABSTOP:0),Layout::radio(n),first+n);
        }
        CheckRadioButton(w,first,last,first+static_cast<int>(icon_display_filter));
        // Separate full-width caption rows underneath both columns.
        const auto resolution=L"16 x 16 source / "+std::to_wstring(preview.w)+L" x "+std::to_wstring(preview.h)+L" preview";
        add(L"STATIC",resolution.c_str(),0,Layout::resolution);
        add(L"STATIC",L"Display only; save bytes and palette unchanged.",0,Layout::explanation);
        add(L"BUTTON",L"Apply",WS_GROUP|WS_TABSTOP|BS_DEFPUSHBUTTON,Layout::apply,IDOK);
        add(L"BUTTON",L"Cancel",WS_TABSTOP,Layout::cancel,IDCANCEL);
        return TRUE;
    }
    if(msg==WM_PAINT) {
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        paint_save_icon(dc,filter_preview_rect,icon_display_filter);
        if(!loaded||wcw::save_icons(*loaded).empty()) {
            RECT r=filter_preview_rect;SetBkMode(dc,TRANSPARENT);
            DrawTextW(dc,L"No save icon",-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        EndPaint(w,&ps);return TRUE;
    }
    if(msg==WM_COMMAND) {
        int id=LOWORD(wp);
        if(id>=first&&id<=last&&HIWORD(wp)==BN_CLICKED) {
            icon_display_filter=wcw::texture_filter_from(id-first);
            CheckRadioButton(w,first,last,id);refresh_icon_views();return TRUE;
        }
        if(id==IDOK) {
            if(!wcw::store_save_icon_filter(icon_display_filter)) {
                MessageBoxW(w,L"Could not save the filtering preference. Try again or cancel.",
                    L"Save Icon Filtering",MB_OK|MB_ICONWARNING);return TRUE;
            }
            EndDialog(w,IDOK);return TRUE;
        }
        if(id==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
    }
    if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
    if(msg==WM_NCDESTROY)icon_filter_dialog=nullptr;
    return FALSE;
}
void open_save_icon_filter(HWND owner) {
    if(IsWindow(icon_filter_dialog)){SetForegroundWindow(icon_filter_dialog);return;}
    const auto original=icon_display_filter;
    struct alignas(DWORD) Template { DLGTEMPLATE dlg; WORD menu,cls,title; };
    Template t{};
    t.dlg.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME;
    t.dlg.cx=100;t.dlg.cy=100;
    auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&t.dlg,owner,save_icon_filter_proc,0);
    if(filter_compact_font){DeleteObject(filter_compact_font);filter_compact_font=nullptr;}
    if(result!=IDOK)icon_display_filter=original;
    if(result==-1)MessageBoxW(owner,L"Unable to open the filtering window.",L"Save Icon Filtering",MB_OK|MB_ICONERROR);
    refresh_icon_views();
}
struct AudioDialog {HWND slider[4]{},value[4]{};};
void audio_refresh(AudioDialog& a){for(int i=0;i<4;++i){int v=int(SendMessageW(a.slider[i],SBM_GETPOS,0,0));wchar_t t[80];swprintf_s(t,L"%d/16  |  %g%%  |  %d (0x%02X)",v,v*100.0/16,v*127/16,v*127/16);SetWindowTextW(a.value[i],t);}}
LRESULT CALLBACK audio_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto a=reinterpret_cast<AudioDialog*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_CREATE){a=new AudioDialog;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(a));const wchar_t* names[]={L"Speech Volume",L"Music Volume",L"Crowd Volume",L"Sound FX"};for(int i=0;i<4;++i){int y=12+i*36;control(w,L"STATIC",names[i],0,10,y,130,28);control(w,L"BUTTON",L"-",WS_TABSTOP,145,y,30,28,600+i*2);a->slider[i]=control(w,L"SCROLLBAR",L"",SBS_HORZ|WS_TABSTOP,180,y+4,180,22);SetScrollRange(a->slider[i],SB_CTL,0,16,FALSE);SetScrollPos(a->slider[i],SB_CTL,(*loaded)[0x208+i],TRUE);control(w,L"BUTTON",L"+",WS_TABSTOP,365,y,30,28,601+i*2);a->value[i]=control(w,L"STATIC",L"",0,405,y,200,28);}control(w,L"BUTTON",L"Defaults",WS_TABSTOP,140,165,100,30,610);control(w,L"BUTTON",L"Apply",WS_TABSTOP,250,165,100,30,611);control(w,L"BUTTON",L"Cancel",WS_TABSTOP,360,165,100,30,612);audio_refresh(*a);return 0;}
    if(msg==WM_HSCROLL&&a){auto h=reinterpret_cast<HWND>(lp);int v=GetScrollPos(h,SB_CTL);switch(LOWORD(wp)){case SB_LINELEFT:--v;break;case SB_LINERIGHT:++v;break;case SB_PAGELEFT:v-=4;break;case SB_PAGERIGHT:v+=4;break;case SB_THUMBTRACK:case SB_THUMBPOSITION:v=HIWORD(wp);break;}SetScrollPos(h,SB_CTL,std::clamp(v,0,16),TRUE);audio_refresh(*a);return 0;}
    if(msg==WM_COMMAND&&a){int id=LOWORD(wp);if(id>=600&&id<608){auto h=a->slider[(id-600)/2];SetScrollPos(h,SB_CTL,std::clamp(GetScrollPos(h,SB_CTL)+(id%2?1:-1),0,16),TRUE);}else if(id==610){for(auto h:a->slider)SetScrollPos(h,SB_CTL,12,TRUE);}else if(id==611){auto staged=*loaded;for(int i=0;i<4;++i){int v=GetScrollPos(a->slider[i],SB_CTL);wcw::set_setting(staged,i,v);SendMessageW(volumes[i],CB_SETCURSEL,v,0);}if(staged!=*loaded){*loaded=staged;dirty=true;}DestroyWindow(w);return 0;}else if(id==612){DestroyWindow(w);return 0;}audio_refresh(*a);return 0;}
    if(msg==WM_NCDESTROY){EnableWindow(GetWindow(w,GW_OWNER),TRUE);delete a;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    return DefWindowProcW(w,msg,wp,lp);
}
void open_audio(HWND owner){if(!loaded)return;for(int i=0;i<4;++i)if((*loaded)[0x208+i]>16){MessageBoxW(owner,L"Invalid volume slider in this save; no changes made.",L"Audio settings",MB_OK|MB_ICONERROR);return;}WNDCLASSW c{};c.lpfnWndProc=audio_proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"WCWAudioDialog";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=GetSysColorBrush(COLOR_WINDOW);RegisterClassW(&c);RECT r{};GetWindowRect(owner,&r);auto w=CreateWindowExW(WS_EX_DLGMODALFRAME,c.lpszClassName,L"Audio settings",WS_CAPTION|WS_SYSMENU,r.left+40,r.top+60,635,245,owner,nullptr,c.hInstance,nullptr);if(w){EnableWindow(owner,FALSE);ShowWindow(w,SW_SHOW);}}
// Dedicated modal dialogs: the original Python layout, not the shared
// prototype editor window. Only Apply commits the staged restriction flags.
struct UnlockDialog {
    wcw::UnlockKind kind;
    wcw::UnlockEdit edit;
    wcw::Save original;
    std::vector<HWND> boxes;
    HWND count{};
    HFONT compact_font{};
    ~UnlockDialog(){if(compact_font)DeleteObject(compact_font);}
    UnlockDialog(wcw::UnlockKind k,const wcw::Save& current,const wcw::Save& base)
        : kind(k), edit(k,current), original(base) {}
};
void unlock_dialog_refresh(UnlockDialog& s) {
    for(std::size_t i=0;i<s.boxes.size();++i)
        SendMessageW(s.boxes[i],BM_SETCHECK,s.edit.checked[i]?BST_CHECKED:BST_UNCHECKED,0);
    auto n=std::count(s.edit.checked.begin(),s.edit.checked.end(),true);
    auto label=std::to_wstring(n)+L" / "+std::to_wstring(s.boxes.size())+L" available or clear";
    SetWindowTextW(s.count,label.c_str());
}
INT_PTR CALLBACK unlock_dialog_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    auto s=reinterpret_cast<UnlockDialog*>(GetWindowLongPtrW(w,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        s=reinterpret_cast<UnlockDialog*>(lp);
        SetWindowLongPtrW(w,DWLP_USER,reinterpret_cast<LONG_PTR>(s));
        const bool roster=s->kind==wcw::UnlockKind::Wrestlers;
        const bool costumes=s->kind==wcw::UnlockKind::Costumes;
        const int width=roster?970:costumes?790:560;
        const int rows=roster?16:static_cast<int>(s->edit.rows.size());
        const int top=61, step=25, bottom=top+rows*step;
        const int height=bottom+76;
        SetWindowTextW(w,roster?L"Wrestler unlocks - USA":costumes?L"Costume unlocks - USA":L"Arena unlocks - USA");
        RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
        const double scale=std::min({1.0,double(work.right-work.left-24)/(width+16),
            double(work.bottom-work.top-24)/(height+40)});
        const auto px=[&](int n){return static_cast<int>(std::lround(n*scale));};
        RECT rect{0,0,px(width),px(height)};
        AdjustWindowRectEx(&rect,static_cast<DWORD>(GetWindowLongPtrW(w,GWL_STYLE)),FALSE,
            static_cast<DWORD>(GetWindowLongPtrW(w,GWL_EXSTYLE)));
        const int ww=rect.right-rect.left, wh=rect.bottom-rect.top;
        SetWindowPos(w,nullptr,work.left+std::max(0L,(work.right-work.left-ww)/2),
            work.top+std::max(0L,(work.bottom-work.top-wh)/2),ww,wh,SWP_NOZORDER);
        if(scale<1.0)s->compact_font=CreateFontW(-std::max(10,px(15)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,
            DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        auto add=[&](const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int cx,int cy,int id=0) {
            auto h=control(w,cls,label,style,px(x),px(y),px(cx),px(cy),id);
            if(h&&s->compact_font)SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(s->compact_font),TRUE);
            return h;
        };
        const wchar_t* hint=roster?L"Checked = available candidate. Internal ID first; [archive row]. Includes six custom templates."
            :costumes?L"Checked = available candidate. Each wrestler group shares one bit; costume slots are zero-based."
            :L"Checked = clear; unchecked = restricted. Alternate/progress untouched.";
        add(L"STATIC",hint,0,12,9,width-24,21);
        add(L"STATIC",L"Static game-code mapping; in-game reward behaviour is not fully verified.",0,12,33,width-24,22);
        for(std::size_t i=0;i<s->edit.rows.size();++i) {
            const int col=roster?static_cast<int>(i)/16:0;
            const int row=roster?static_cast<int>(i)%16:static_cast<int>(i);
            const int cell=roster?(width-24)/4:width-24;
            auto h=add(L"BUTTON",s->edit.rows[i].label.c_str(),BS_AUTOCHECKBOX|WS_TABSTOP,
                12+col*cell,top+row*step,cell-4,step,700+static_cast<int>(i));
            if(!h){EndDialog(w,-1);return TRUE;}
            s->boxes.push_back(h);
        }
        s->count=add(L"STATIC",L"",0,12,bottom+4,width-24,20);
        const int x=(width-500)/2;
        add(L"BUTTON",roster?L"Unlock all 64 IDs":costumes?L"Unlock all costumes":L"Unlock all arenas",
            WS_TABSTOP,x,bottom+31,175,30,780);
        add(L"BUTTON",L"Restore original",WS_TABSTOP,x+181,bottom+31,135,30,781);
        add(L"BUTTON",L"Apply",WS_TABSTOP|BS_DEFPUSHBUTTON,x+322,bottom+31,85,30,IDOK);
        add(L"BUTTON",L"Cancel",WS_TABSTOP,x+413,bottom+31,85,30,IDCANCEL);
        unlock_dialog_refresh(*s);
        return TRUE;
    }
    if(msg==WM_COMMAND&&s) {
        const int id=LOWORD(wp);
        if(id==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
        if(id==IDOK){EndDialog(w,IDOK);return TRUE;}
        if(id==780)s->edit.unlock_all();
        else if(id==781)s->edit.restore(s->original);
        else if(id>=700&&id<700+static_cast<int>(s->boxes.size())) {
            auto i=static_cast<std::size_t>(id-700);
            s->edit.checked[i]=SendMessageW(s->boxes[i],BM_GETCHECK,0,0)==BST_CHECKED;
        } else return FALSE;
        unlock_dialog_refresh(*s);
        return TRUE;
    }
    if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
    return FALSE;
}
void open_unlock_dialog(HWND owner,wcw::UnlockKind kind) {
    if(!loaded||!baseline){MessageBoxW(owner,L"Open a save first.",L"No save",MB_OK);return;}
    UnlockDialog state(kind,*loaded,*baseline);
    // Standard empty dialog template (no menu, class, or title). The controls
    // are created above so the exact same native font is used as the dashboard.
    struct alignas(DWORD) Template { DLGTEMPLATE dlg; WORD menu, cls, title; };
    Template t{};
    t.dlg.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME;
    t.dlg.cdit=0; t.dlg.cx=100; t.dlg.cy=100;
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&t.dlg,owner,
        unlock_dialog_proc,reinterpret_cast<LPARAM>(&state));
    if(result==-1){MessageBoxW(owner,L"Unable to create unlock dialog.",L"Unlocks",MB_OK|MB_ICONERROR);return;}
    if(result!=IDOK)return;
    if(!loaded||!baseline||*baseline!=state.original){
        MessageBoxW(owner,L"The loaded save changed. Reopen the unlock dialog.",L"Unlocks",MB_OK|MB_ICONWARNING);return;
    }
    if(state.edit.apply(*loaded)){
        dirty=true;
        SetWindowTextW(status,L"Unlock flags edited in memory. Export a new save to retain changes.");
    }
}
void show_editor_section(int section){
    for(HWND h=GetWindow(editor,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){RECT r{};GetWindowRect(h,&r);POINT p{r.left,r.top};ScreenToClient(editor,&p);int id=GetDlgCtrlID(h);bool visible=false;
        switch(section){case 2:visible=p.x<630&&p.y>=120&&p.y<260;break;case 3:visible=p.x<630&&p.y>=450&&p.y<490&&id!=206;break;case 4:visible=p.x<630&&p.y>=280&&p.y<320;break;case 5:visible=p.x<630&&p.y>=320&&p.y<360;break;case 6:visible=p.x<630&&p.y>=360&&p.y<400;break;case 7:visible=p.x<630&&p.y>=400&&p.y<450;break;case 8:visible=(p.x>=650&&p.y>=120)||(p.x<630&&p.y>=495&&id!=207);break;default:visible=true;}
        ShowWindow(h,visible?SW_SHOW:SW_HIDE);}
    SetWindowTextW(editor,L"WCW Save Editor - editing controls");ShowWindow(editor,SW_SHOW);SetForegroundWindow(editor);
}
LRESULT CALLBACK dashboard_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_CTLCOLORSTATIC){SetBkMode(reinterpret_cast<HDC>(wp),TRANSPARENT);return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));}
    if(msg==WM_CREATE){
        const wchar_t* actions[]={L"Display scale",L"Open",L"Audio settings",L"Options",L"Wrestlers",L"Costumes",L"Arenas",L"CAW bonuses",L"CAW Editor",L"Resource map",L"Game Assets",L"3D Preview",L"Roster Preview",L"Edit byte",L"Toggle bit",L"Reset",L"Diagnostics",L"Export 16 KiB",L"Compare / CSV"};
        for(int i=0;i<19;++i)control(w,L"BUTTON",actions[i],WS_TABSTOP,8+(i%10)*124,8+(i/10)*28,120,25,500+i);
        control(w,L"BUTTON",L"Save icon",BS_GROUPBOX,8,72,150,188);
        dashboard_icon=control(w,L"STATIC",L"",0,19,92,128,128);dashboard_icon_original=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(dashboard_icon,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(dashboard_icon_proc)));
        control(w,L"BUTTON",L"Filtering...",WS_TABSTOP,19,225,128,26,icon_filter_button_id);
        control(w,L"BUTTON",L"Save information",BS_GROUPBOX,168,72,1090,188);
        const wchar_t* labels[]={L"Title:",L"File:",L"Format:",L"Product / identifier:",L"Region:",L"Save size / blocks:",L"Icon frames:",L"Game CRC16:"};
        for(int i=0;i<8;++i){int x=182+(i/4)*520,y=96+(i%4)*30;metadata_labels[i]=control(w,L"STATIC",labels[i],0,x,y,150,25);metadata_fields[i]=control(w,L"STATIC",L"-",0,x+152,y,350,25);}
        dashboard_status=control(w,L"STATIC",L"Open a WCW save or memory card",0,8,264,1240,24);
        WNDCLASSW h{};h.lpfnWndProc=hex_proc;h.hInstance=GetModuleHandleW(nullptr);h.lpszClassName=L"WCWEmbeddedHex";h.hCursor=LoadCursorW(nullptr,IDC_ARROW);h.hbrBackground=GetSysColorBrush(COLOR_WINDOW);RegisterClassW(&h);
        embedded_hex=CreateWindowExW(0,h.lpszClassName,L"",WS_CHILD|WS_VISIBLE,0,290,1260,400,w,nullptr,h.hInstance,nullptr);
        SetTimer(w,1,250,nullptr);return 0;
    }
    if(msg==WM_SIZE&&embedded_hex){int width=LOWORD(lp);int col=std::max(200,(width-190)/2);for(int i=0;i<8;++i){int x=182+(i/4)*col,y=96+(i%4)*30;MoveWindow(metadata_labels[i],x,y,145,25,TRUE);MoveWindow(metadata_fields[i],x+145,y,std::max(50,col-150),25,TRUE);}for(int i=0;i<19;++i){int cell=std::max(1,(width-16)/10);MoveWindow(GetDlgItem(w,500+i),8+(i%10)*cell,8+(i/10)*28,std::max(1,cell-4),25,TRUE);}MoveWindow(embedded_hex,0,290,LOWORD(lp),std::max(1,int(HIWORD(lp))-290),TRUE);return 0;}
    if(msg==WM_TIMER&&wp==1){if(SendMessageW(icon_animate,BM_GETCHECK,0,0)==BST_CHECKED)++icon_frame;else icon_frame=0;if(loaded){auto m=save_metadata+L"\nProduct / identifier: SLUS-01274 / WCWBSA   |   Region: North America (expected)\nGame CRC16: "+(wcw::checksums_valid(*loaded)?std::wstring(L"Valid"):std::wstring(L"Needs repair on export"));metadata_values[7]=wcw::checksums_valid(*loaded)?L"Valid":L"Needs repair on export";for(int i=0;i<8;++i)SetWindowTextW(metadata_fields[i],metadata_values[i].c_str());wchar_t t[1024]{};GetWindowTextW(status,t,1024);SetWindowTextW(dashboard_status,t);}refresh_icon_views();return 0;}
    if(msg==WM_COMMAND&&LOWORD(wp)==icon_filter_button_id&&HIWORD(wp)==BN_CLICKED){open_save_icon_filter(w);return 0;}
    if(msg==WM_COMMAND){int i=LOWORD(wp)-500;try{if(i==1)open_save(w);else if(i==2)open_audio(w);else if(i>=4&&i<=6)open_unlock_dialog(w,static_cast<wcw::UnlockKind>(i-4));else if(i>=3&&i<=8)show_editor_section(i);else if(i==10)open_assets(w);else if(i==11)wcw::open_model_window(w);else if(i==12)open_roster_preview(w);else if(i==13){auto s=reinterpret_cast<HexState*>(GetWindowLongPtrW(embedded_hex,GWLP_USERDATA));if(s)SetFocus(s->offset);}else if(i==15&&baseline&&MessageBoxW(w,L"Discard all edits?",L"Reset",MB_YESNO)==IDYES){loaded=baseline;dirty=false;refresh_caw();for(int j=0;j<4;++j)SendMessageW(volumes[j],CB_SETCURSEL,(*loaded)[0x208+j],0);for(int j=0;j<2;++j)SendMessageW(options[j],BM_SETCHECK,((*loaded)[0x20c]&(1<<j))?BST_CHECKED:BST_UNCHECKED,0);int j=selection(bonus);if(j>=0&&j<63)SendMessageW(bonus_value,CB_SETCURSEL,(*loaded)[0x439+j],0);}else if(i==16)show_metadata(w);else if(i==17&&loaded)export_current(w);else if(i==0||i==9||i==14||i==18)MessageBoxW(w,L"This Python feature is not yet ported.",L"Native parity",MB_OK); }catch(const std::exception& e){MessageBoxA(w,e.what(),"Save Editor",MB_ICONERROR);}return 0;}
    if(msg==WM_CLOSE){if(dirty&&MessageBoxW(w,L"Discard unsaved changes?",L"Close",MB_YESNO)!=IDYES)return 0;DestroyWindow(w);return 0;}
    if(msg==WM_DESTROY){KillTimer(w,1);if(IsWindow(editor))DestroyWindow(editor);PostQuitMessage(0);return 0;}
    return DefWindowProcW(w,msg,wp,lp);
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
        icon_animate=control(window,L"BUTTON",L"Animate icon",BS_AUTOCHECKBOX|WS_TABSTOP,790,20,125,24,203);
        SendMessageW(icon_animate,BM_SETCHECK,BST_CHECKED,0);
        control(window,L"BUTTON",L"Filtering...",WS_TABSTOP,920,20,140,27,204);
        if(!CreateWindowExW(0,L"BUTTON",L"Open save...",WS_CHILD|WS_VISIBLE|WS_TABSTOP,20,70,150,30,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(100)),GetModuleHandleW(nullptr),nullptr)) return -1;
        control(window,L"BUTTON",L"Export edited copy...",WS_TABSTOP,180,70,180,30,101);
        control(window,L"BUTTON",L"3D Model Viewer...",WS_TABSTOP,220,565,190,30,207);
        control(window,L"BUTTON",L"Hex editor...",WS_TABSTOP,480,450,140,30,206);
        control(window,L"BUTTON",L"Save metadata...",WS_TABSTOP,1000,70,160,30,205);
        control(window,L"BUTTON",L"Game Assets...",WS_TABSTOP,810,70,180,30,202);
        control(window,L"BUTTON",L"Roster Previewer...",WS_TABSTOP,620,70,180,30,201);
        control(window,L"BUTTON",L"Extract All disc assets...",WS_TABSTOP,380,70,220,30,200);
        {
            constexpr const wchar_t* names[]={L"Speech Volume",L"Music Volume",L"Crowd Volume",L"Sound FX"};
            for(int i=0;i<4;++i) {
                control(window,L"STATIC",names[i],0,20,120+i*35,150,25);
                volumes[i]=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,180,120+i*35,100,250);
                if(!volumes[i]) return -1;
                populate(volumes[i],17);
            }
            control(window,L"BUTTON",L"Apply volumes",WS_TABSTOP,300,120,150,30,110);
            control(window,L"BUTTON",L"Wrestler unlocks...",WS_TABSTOP,20,280,240,30,120);
            control(window,L"BUTTON",L"Costume unlocks...",WS_TABSTOP,20,320,240,30,130);
            control(window,L"BUTTON",L"Arena unlocks...",WS_TABSTOP,20,360,240,30,140);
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
            control(window,L"STATIC",L"CAW slot (0-7)",0,650,120,180,25);
            caw_slot=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,650,145,180,250,171);
            populate(caw_slot,8);
            for(int i=0;i<2;++i) {
                control(window,L"STATIC",i?L"Second name":L"First name",0,650,180+i*55,180,20);
                caw_name[i]=control(window,L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,650,200+i*55,230,25);
                SendMessageW(caw_name[i],EM_SETLIMITTEXT,21,0);
            }
            for(int i=0;i<8;++i) {
                auto label=L"Attribute "+std::to_wstring(i+1);
                int x=650+(i%2)*120, y=300+(i/2)*55;
                control(window,L"STATIC",label.c_str(),0,x,y,115,20);
                caw_attr[i]=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,x,y+20,100,250);
                populate(caw_attr[i],11);
            }
            control(window,L"STATIC",L"Unallocated points",0,650,525,200,20);
            caw_points=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,650,545,100,250);
            populate(caw_points,71);
            caw_apply=control(window,L"BUTTON",L"Apply CAW",WS_TABSTOP,760,545,120,30,170);
            caw_status=control(window,L"STATIC",L"",0,650,585,250,40);
            control(window,L"STATIC",L"CAW appearance group",0,920,120,220,25);
            appearance_group=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,920,145,200,250,184);
            populate(appearance_group,40);
            appearance_value=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,920,180,100,250);
            control(window,L"BUTTON",L"Apply selector",WS_TABSTOP,1030,180,140,30,180);
            control(window,L"BUTTON",L"Apply with defaults...",WS_TABSTOP,920,220,250,30,182);
            control(window,L"STATIC",L"Colour parameter index",0,920,260,220,25);
            appearance_param=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,920,285,100,150,185);
            for(int i=0;i<4;++i) {
                appearance_bytes[i]=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,920+i*65,325,60,250);
                populate(appearance_bytes[i],256);
            }
            control(window,L"BUTTON",L"Apply colour bytes",WS_TABSTOP,920,365,250,30,181);
            control(window,L"STATIC",L"Original costume preset",0,920,410,250,25);
            preset_wrestler=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,920,440,250,250,188);
            for(auto name:wcw::roster_names) SendMessageW(preset_wrestler,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
            SendMessageW(preset_wrestler,CB_SETCURSEL,0,0);
            preset_costume=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,920,475,250,250);
            populate_named_costumes(preset_costume,selection(preset_wrestler),shared_costume_names);
            control(window,L"BUTTON",L"Import preset database...",WS_TABSTOP,920,515,250,30,183);
            control(window,L"STATIC",L"Copy selected group from slot",0,920,550,260,20);
            copy_source=control(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,920,575,70,200);
            populate(copy_source,8);
            copy_parameters=control(window,L"BUTTON",L"Include colour bytes",BS_AUTOCHECKBOX|WS_TABSTOP,995,575,180,25);
            SendMessageW(copy_parameters,BM_SETCHECK,BST_CHECKED,0);
            control(window,L"BUTTON",L"Copy group",WS_TABSTOP,920,610,250,30,186);
            control(window,L"STATIC",L"CAW moveset (selected slot)",0,20,495,300,25);
            control(window,L"BUTTON",L"Import roster preset...",WS_TABSTOP,20,525,190,30,190);
            control(window,L"BUTTON",L"Import 308 bytes...",WS_TABSTOP,220,525,180,30,191);
            control(window,L"BUTTON",L"Import 310 bytes...",WS_TABSTOP,410,525,180,30,192);
            control(window,L"BUTTON",L"Export moveset...",WS_TABSTOP,20,565,190,30,193);
            control(window,L"STATIC",L"Roster preset uses the wrestler selected in the appearance panel.",0,20,605,600,30);
            refresh_caw();
        }
        return 0;
    case WM_CLOSE:
        if(dashboard&&IsWindow(dashboard)){ShowWindow(window,SW_HIDE);return 0;}
        if(dirty && MessageBoxW(window,L"Discard unsaved changes?",L"Close",MB_YESNO|MB_ICONWARNING)!=IDYES) return 0;
        DestroyWindow(window); return 0;
    case WM_COMMAND:
        if(LOWORD(w)==188 && HIWORD(w)==CBN_SELCHANGE) { populate_named_costumes(preset_costume,selection(preset_wrestler),shared_costume_names); return 0; }
        if(LOWORD(w)==184 && HIWORD(w)==CBN_SELCHANGE) { refresh_appearance(); return 0; }
        if(LOWORD(w)==185 && HIWORD(w)==CBN_SELCHANGE) {
            if(loaded) { int slot=selection(caw_slot), g=selection(appearance_group), p=selection(appearance_param); if(slot>=0 && g>=0 && p>=0 && p<wcw::group_at(g).n) for(int i=0;i<4;++i) SendMessageW(appearance_bytes[i],CB_SETCURSEL,(*loaded)[wcw::caw_base(slot)+wcw::group_at(g).param+p*4+i],0); }
            return 0;
        }
        if(LOWORD(w)==171 && HIWORD(w)==CBN_SELCHANGE) { refresh_caw(); return 0; }
        if(LOWORD(w)==151 && HIWORD(w)==CBN_SELCHANGE) {
            int i=selection(bonus);
            if(i>=0 && i<63) {
                SendMessageW(bonus_value,CB_RESETCONTENT,0,0);
                populate(bonus_value,wcw::bonus_caps[i]+1);
                if(loaded) SendMessageW(bonus_value,CB_SETCURSEL,(*loaded)[0x439+i],0);
            }
            return 0;
        }
        if(LOWORD(w)==204 && HIWORD(w)==BN_CLICKED) { open_save_icon_filter(window); return 0; }
        if(LOWORD(w)==207 && HIWORD(w)==BN_CLICKED) { try{wcw::open_model_window(window);}catch(const std::exception& e){MessageBoxA(window,e.what(),"Model preview error",MB_ICONERROR);} return 0; }
        if(LOWORD(w)==206 && HIWORD(w)==BN_CLICKED) { open_hex(window); return 0; }
        if(LOWORD(w)==205 && HIWORD(w)==BN_CLICKED) { show_metadata(window); return 0; }
        if(LOWORD(w)==202 && HIWORD(w)==BN_CLICKED) { open_assets(window); return 0; }
        if(LOWORD(w)==201 && HIWORD(w)==BN_CLICKED) { open_roster_preview(window); return 0; }
        if(LOWORD(w)==200 && HIWORD(w)==BN_CLICKED) { extract_disc(window); return 0; }
        if(LOWORD(w)==100 && HIWORD(w)==BN_CLICKED) { open_save(window); return 0; }
        if(HIWORD(w)==BN_CLICKED && (LOWORD(w)==120 || LOWORD(w)==130 || LOWORD(w)==140)) {
            open_unlock_dialog(window,static_cast<wcw::UnlockKind>((LOWORD(w)-120)/10));return 0;
        }
        if(HIWORD(w)==BN_CLICKED && LOWORD(w)>=101) { edit(window,LOWORD(w)); return 0; }
        break;
    case WM_PAINT:{
        PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);
        paint_save_icon(dc,prototype_icon_rect,icon_display_filter);
        EndPaint(window,&ps);return 0;}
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
    // Keep logical 96-DPI coordinates and let Windows scale the complete interface consistently.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);
    icon_display_filter=wcw::load_save_icon_filter();
    ui_font=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    hex_font=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FIXED_PITCH,L"Consolas");
    WNDCLASSW wc{};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    wc.lpszClassName = class_name;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&wc)) return 1;
    HWND window = CreateWindowExW(0, class_name,
        L"WCW Backstage Assault Save Editor - Native Prototype",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1220, 720,
        nullptr, nullptr, instance, nullptr);
    if (!window) return 2;
    editor=window;
    WNDCLASSW dc{};dc.lpfnWndProc=dashboard_proc;dc.hInstance=instance;dc.lpszClassName=L"WCWNativeDashboard";dc.hCursor=LoadCursorW(nullptr,IDC_ARROW);dc.hbrBackground=GetSysColorBrush(COLOR_WINDOW);RegisterClassW(&dc);
    dashboard=CreateWindowExW(0,dc.lpszClassName,L"WCW Save Research Editor v26 - Native",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,std::min(1280,GetSystemMetrics(SM_CXSCREEN)-24),std::min(720,GetSystemMetrics(SM_CYSCREEN)-80),nullptr,nullptr,instance,nullptr);if(!dashboard)return 2;ShowWindow(dashboard,show);
    MSG msg{};
    BOOL result;
    while ((result = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DeleteObject(ui_font);DeleteObject(hex_font);
    return result == -1 ? 3 : static_cast<int>(msg.wParam);
}

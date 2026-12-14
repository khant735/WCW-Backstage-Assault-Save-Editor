#pragma once
#include <windows.h>
#include <filesystem>
#include <array>
#include <vector>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <cmath>
#include "../native/vulkan/texture_filter.hpp"
namespace wcw {
class VulkanTransport {
    HMODULE module{};void* handle{};
    using Error=const char*(__cdecl*)();
    using Destroy=void(__cdecl*)(void*);
    using Present=int(__cdecl*)(void*,const float*);
    using Render=int(__cdecl*)(void*,const float*,int,std::uint8_t*,size_t);
    using Update=int(__cdecl*)(void*,const float*,size_t);
    using SetFilter=int(__cdecl*)(void*,unsigned);
    Update update_fn{};SetFilter filter_fn{};
    bool live_filter{};
    Error error_fn{};Destroy destroy_fn{};Present present_fn{};Render render_fn{};
    unsigned width{},height{};bool direct{};
    template<class T>T symbol(const char* name){auto p=GetProcAddress(module,name);if(!p)throw std::runtime_error(std::string("Missing Vulkan export: ")+name);return reinterpret_cast<T>(p);}
    static std::string utf8(const std::filesystem::path& p){auto s=p.u8string();return {s.begin(),s.end()};}
    void close()noexcept{if(handle&&destroy_fn)destroy_fn(handle);handle=nullptr;if(module)FreeLibrary(module);module=nullptr;}
public:
    std::string gpu;
    VulkanTransport(const VulkanTransport&)=delete;VulkanTransport& operator=(const VulkanTransport&)=delete;
    VulkanTransport(const std::filesystem::path& dll,const std::filesystem::path& mesh,const std::filesystem::path& atlas,unsigned w,unsigned h,TextureFilter filter=TextureFilter::Nearest,HWND window=nullptr,bool vsync=true,unsigned frames=2,bool animated=false):width(w),height(h),direct(window!=nullptr){
        if(animated&&direct)throw std::runtime_error("CAT playback requires off-screen mode");
        if(!w||!h||w>8192||h>8192||frames<1||frames>3)throw std::runtime_error("Invalid Vulkan viewport");
        auto full=std::filesystem::absolute(dll);
        module=LoadLibraryExW(full.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if(!module)throw std::runtime_error("Cannot load Vulkan renderer DLL");
        try{
            if(symbol<unsigned(__cdecl*)()>("wcw_vk_abi")()!=1)throw std::runtime_error("Unsupported Vulkan ABI");
            error_fn=symbol<Error>("wcw_vk_error");destroy_fn=symbol<Destroy>("wcw_vk_destroy");
            auto shader_dir=full.parent_path()/L"shaders";
            auto m=utf8(mesh),a=utf8(atlas),s=utf8(shader_dir);
            filter_fn=reinterpret_cast<SetFilter>(GetProcAddress(module,"wcw_vk_set_texture_filter"));
            live_filter=filter_fn&&std::filesystem::is_regular_file(shader_dir/L"mesh_filter.frag.spv");
            const int linear=filter==TextureFilter::Bilinear?1:0;
            if(filter==TextureFilter::Bicubic&&!live_filter)throw std::runtime_error("Bicubic requires the updated Vulkan DLL and shaders");
            if(direct){present_fn=symbol<Present>("wcw_vk_present");auto create=symbol<void*(__cdecl*)(const char*,const char*,const char*,unsigned,unsigned,int,void*,int,unsigned)>("wcw_vk_create_direct_buffered");handle=create(m.c_str(),a.c_str(),s.c_str(),w,h,linear,window,vsync,frames);}
            else{render_fn=symbol<Render>("wcw_vk_render");if(animated)update_fn=symbol<Update>("wcw_vk_update_positions");auto create=symbol<void*(__cdecl*)(const char*,const char*,const char*,unsigned,unsigned,int)>(animated?"wcw_vk_create_animated":"wcw_vk_create");handle=create(m.c_str(),a.c_str(),s.c_str(),w,h,linear);}
            if(!handle)throw std::runtime_error(error());
            if(live_filter)set_texture_filter(filter);
            auto name=symbol<const char*(__cdecl*)(void*)>("wcw_vk_device")(handle);if(name)gpu=name;
        }catch(...){close();throw;}
    }
    ~VulkanTransport(){close();}
    std::string error()const{auto s=error_fn?error_fn():nullptr;return s?s:"Unknown Vulkan error";}
    bool supports_live_filter()const{return live_filter;}
    void set_texture_filter(TextureFilter mode){
        if(!live_filter||!filter_fn)throw std::runtime_error("Install the updated Vulkan DLL and filtering shader");
        if(!filter_fn(handle,static_cast<unsigned>(mode)))throw std::runtime_error(error());
    }
    void update_positions(const std::vector<float>& xyz){
        if(!update_fn||xyz.empty()||xyz.size()%3)throw std::runtime_error("Invalid animation update");
        if(!update_fn(handle,xyz.data(),xyz.size()/3))throw std::runtime_error(error());
    }
    std::vector<std::uint8_t> render(const std::array<float,16>& matrix,bool picking=false){
        for(auto v:matrix)if(!std::isfinite(v))throw std::runtime_error("Invalid camera matrix");
        if(direct){if(picking)throw std::runtime_error("Direct picking unsupported");if(!present_fn(handle,matrix.data()))throw std::runtime_error(error());return {};}
        std::vector<std::uint8_t> pixels(size_t(width)*height*4);if(!render_fn(handle,matrix.data(),picking,pixels.data(),pixels.size()))throw std::runtime_error(error());return pixels;
    }
};
}

#pragma once
#include "save_icon_filter.hpp"
#ifdef _WIN32
#include <windows.h>
namespace wcw {
inline constexpr wchar_t save_icon_preferences_key[]=L"Software\\WCWBackstageAssault\\SaveEditor";
inline constexpr wchar_t save_icon_preferences_value[]=L"SaveIconFilter";
inline TextureFilter load_save_icon_filter(const wchar_t* key=save_icon_preferences_key) {
    DWORD value=0,size=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,key,save_icon_preferences_value,RRF_RT_REG_DWORD,
                    nullptr,&value,&size)!=ERROR_SUCCESS||size!=sizeof(value))
        return TextureFilter::Nearest;
    return save_icon_filter_preference(value);
}
inline bool store_save_icon_filter(TextureFilter filter,const wchar_t* key=save_icon_preferences_key) {
    if(!valid_texture_filter(static_cast<unsigned>(filter)))return false;
    HKEY opened{};
    if(RegCreateKeyExW(HKEY_CURRENT_USER,key,0,nullptr,REG_OPTION_NON_VOLATILE,
                       KEY_SET_VALUE,nullptr,&opened,nullptr)!=ERROR_SUCCESS)return false;
    DWORD value=static_cast<DWORD>(filter);
    auto result=RegSetValueExW(opened,save_icon_preferences_value,0,REG_DWORD,
        reinterpret_cast<const BYTE*>(&value),sizeof(value));
    RegCloseKey(opened);
    return result==ERROR_SUCCESS;
}
}
#endif

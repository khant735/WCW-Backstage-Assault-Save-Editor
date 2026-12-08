#pragma once
#include "save_core.hpp"
#include "texture_core.hpp"
namespace wcw {
inline std::vector<Image> save_icons(const Save& save){
    std::vector<Image> frames;
    if(save[2]<0x11||save[2]>0x13)return frames;
    for(unsigned n=0;n<unsigned(save[2]-0x10);++n)
        frames.push_back(raw_texture(save,16,16,8,128+n*128,4,96));
    return frames;
}
}

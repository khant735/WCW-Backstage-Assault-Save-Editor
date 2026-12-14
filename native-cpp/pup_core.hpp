#pragma once
#include "texture_core.hpp"
#include <string>
namespace wcw {
struct Pup {unsigned w,h;std::span<const std::uint8_t> indices,palette;};
inline Pup pup_pixels(std::span<const std::uint8_t> b){
    if(b.size()<0x550||b[0]>3||tex_le(b,0x310,4)!=0x50504853)throw std::runtime_error("PUP wrapper");
    auto w=tex_le(b,0x334,2),h=tex_le(b,0x336,2);auto n=std::uint64_t(w)*h;
    if(!w||!h||n+0x550!=b.size()||tex_le(b,0x330,4)!=((n+16)<<8|0x41)||b[0x340+n]!=0x23)throw std::runtime_error("PUP bounds");
    return {w,h,b.subspan(0x340,n),b.subspan(0x350+n,512)};
}
inline bool near_black(unsigned v){return (v&0x7fff&~0x421u)==0;}
inline bool green(unsigned v){return v==0x03e0||v==0x83e0;}
// The head and abdominal detail descriptors share the first 32 skin
// shades with the corresponding skint layers. Their embedded palettes are
// authoring defaults, not the selected costume skin palette. Retain source
// transparency and any extra detail colour (index 32 on some original PUPs).
inline std::vector<std::uint8_t> skin_detail_palette(std::span<const std::uint8_t> b,
                                                     std::span<const std::uint8_t> skin){
    auto p=pup_pixels(b);
    if(skin.size()!=512)throw std::runtime_error("Skin PAL size");
    if(*std::max_element(p.indices.begin(),p.indices.end())>32)
        throw std::runtime_error("Skin detail index range");
    std::vector<std::uint8_t> out(p.palette.begin(),p.palette.end());
    for(unsigned i=0;i<32;++i)
        if(!green(tex_le(p.palette,2*i,2))) {
            out[2*i]=skin[2*i];out[2*i+1]=skin[2*i+1];
        }
    return out;
}
inline Image render_pup(std::span<const std::uint8_t> b,std::span<const std::uint8_t> pal={},bool overlay=false,bool recoloured=false){
    auto p=pup_pixels(b);bool external=!pal.empty();if(!external)pal=p.palette;
    if(pal.size()!=512)throw std::runtime_error("PAL size");
    if(external&&!overlay&&*std::max_element(p.indices.begin(),p.indices.end())>=32)throw std::runtime_error("Skin index range");
    std::array<Pixel,256> colors{};
    for(unsigned i=0;i<256;++i){auto word=tex_le(pal,i*2,2),alpha=recoloured?tex_le(p.palette,i*2,2):word;
        bool transparent=overlay?green(alpha):word==0;
        if(!recoloured&&(overlay||external)&&near_black(word)){word=0x421;transparent=false;}
        colors[i]=psx_color(word);colors[i][3]=transparent?0:255;}
    Image im{p.w,p.h,{}};im.pixels.reserve(p.indices.size());for(auto i:p.indices)im.pixels.push_back(colors[i]);return im;
}
inline Image pup_mask(std::span<const std::uint8_t> b,unsigned index){
    auto p=pup_pixels(b);if(!index||index>b[0])throw std::runtime_error("PUP mask index");
    Image im{p.w,p.h,{}};for(auto i:p.indices){auto v=b[16+(index-1)*256+i];im.pixels.push_back({v,v,v,255});}return im;
}
inline int native_brightness(int c,int s){
    if(s<128)return (c*(s+(s*(128-s)>>8)))>>7;
    if(s==128)return c;
    int d=s-128;s-=(d*(128-d))>>8;return std::min(255,(c*(255-s)+(s-128)*255)>>7);
}
inline std::array<int,256> inverse_brightness(){
    std::array<int,256> curve{},out{};for(int i=0;i<256;++i)curve[i]=native_brightness(128,i);
    for(int v=0;v<256;++v){if(v==128){out[v]=128;continue;}int lo=v<128?0:128,hi=v<128?128:256,j=lo;
        while(j<hi&&curve[j]<=v)++j;
        if(j==hi)out[v]=v<128?128:255;
        else if(v<128)out[v]=v-curve[j-1]<curve[j]-v?j-1:j;
        else out[v]=curve[j]-v<v-curve[j-1]?j:j-1;
    }return out;
}
inline int luminance(unsigned w){return (29*((w&31)<<3)+60*(((w>>5)&31)<<3)+11*(((w>>10)&31)<<3))/100;}
// FLUFF 800EC100 remaps the source palette, skipping the green cutout,
// before building shared masks. The descriptor's last source index is
// inclusive, but 800ECC5C recolours only 'count' destination entries.
struct PupColourSlots {
    std::vector<unsigned> words;
    std::vector<std::uint8_t> local;
    std::vector<std::array<std::uint8_t,3>> masks;
};
inline PupColourSlots pup_colour_slots(std::span<const std::uint8_t> b,unsigned count){
    auto p=pup_pixels(b);
    if(!count||count>256)throw std::runtime_error("Palette count");
    PupColourSlots out;
    for(unsigned i=0;i<=std::min(count,255u)&&out.words.size()<count;++i){
        auto word=tex_le(p.palette,i*2,2);
        if(green(word))continue;
        out.local.push_back(static_cast<std::uint8_t>(i));
        out.words.push_back(near_black(word)?0x421:word);
        std::array<std::uint8_t,3> m{};
        for(unsigned j=0;j<b[0];++j)m[j]=b[16+j*256+i];
        out.masks.push_back(m);
    }
    return out;
}
// 800EB844 merges masks from subsequent regions using 800EB07C;
// nonzero incoming entries augment rather than erase the existing mask.
inline void merge_pup_colour_masks(PupColourSlots& dst,const PupColourSlots& src){
    if(dst.words!=src.words)throw std::runtime_error("Incompatible shared palette");
    for(std::size_t i=0;i<dst.words.size();++i)for(unsigned j=0;j<3;++j)
        if(src.masks[i][j])dst.masks[i][j]=src.masks[i][j];
}
inline std::vector<std::uint8_t> render_masked_palette(std::span<const std::uint8_t> b,
    std::span<const Pixel> params,const PupColourSlots& slots){
    auto p=pup_pixels(b);
    auto n=std::min<std::size_t>(params.size(),3);bool active=false;
    for(std::size_t j=0;j<n;++j)active|=params[j]!=Pixel{};
    if(!active)return {};
    std::array<unsigned,256> words{};for(unsigned i=0;i<256;++i){
        auto w=tex_le(p.palette,i*2,2);words[i]=near_black(w)?0x421:w;
    }
    static const auto inverse=inverse_brightness();
    for(std::size_t j=0;j<n;++j){
        std::vector<std::size_t> selected;int sum=0;
        for(std::size_t i=0;i<slots.words.size();++i)if(slots.masks[i][j]){
            selected.push_back(i);sum+=luminance(slots.words[i]);
        }
        if(selected.empty())continue;
        int delta=128-inverse[sum/static_cast<int>(selected.size())];
        for(auto i:selected){
            auto local=slots.local.at(i);
            if(params[j]==Pixel{}){words[local]=slots.words[i];continue;}
            int l=luminance(slots.words[i])+delta;if(l<0||l>255)l=255;unsigned w=0;
            for(unsigned c=0;c<3;++c)w|=unsigned(native_brightness(params[j][c]*l/255,params[j][3])>>3)<<(c*5);
            words[local]=w?w:0x421;
        }
    }
    std::vector<std::uint8_t> out;for(auto w:words){out.push_back(static_cast<std::uint8_t>(w));out.push_back(static_cast<std::uint8_t>(w>>8));}return out;
}
inline std::vector<std::uint8_t> masked_palette(std::span<const std::uint8_t> b,std::span<const Pixel> params,unsigned count){
    return render_masked_palette(b,params,pup_colour_slots(b,count));
}
inline std::pair<unsigned,std::string> skin_selection(std::span<const std::uint8_t> preset){
    if(preset.size()!=246||preset[0]>7)throw std::runtime_error("Skin preset");
    unsigned s=preset[1];if(!((s>=1&&s<=7)||(s>=10&&s<=14)))throw std::runtime_error("Skin selector");
    return {preset[0]<6?1u:2u,std::string("SKINT10")+"0123456789ABCDEF"[s]+".pal"};
}
}

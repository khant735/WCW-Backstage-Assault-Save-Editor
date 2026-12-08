#pragma once
#include "refpack.hpp"
#include <array>
#include <algorithm>
namespace wcw {
using Bytes=std::vector<std::uint8_t>;
using Pixel=std::array<std::uint8_t,4>;
struct Image { unsigned width,height; std::vector<Pixel> pixels; };
inline unsigned tex_le(std::span<const std::uint8_t> b,std::size_t p,unsigned n){
    if(p>b.size()||n>b.size()-p)throw std::runtime_error("Truncated texture");
    unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(b[p+i])<<(8*i);return v;
}
inline Pixel psx_color(unsigned v){
    return {static_cast<std::uint8_t>((v&31)*255/31),static_cast<std::uint8_t>(((v>>5)&31)*255/31),static_cast<std::uint8_t>(((v>>10)&31)*255/31),static_cast<std::uint8_t>(v?255:0)};
}
inline Image raw_texture(std::span<const std::uint8_t> b,unsigned w,unsigned h,unsigned stride,std::size_t offset,unsigned mode,std::size_t palette=0){
    if(!w||!h||w>2048||h>2048||(mode!=4&&mode!=8&&mode!=16))throw std::runtime_error("Invalid texture dimensions or mode");
    unsigned row=mode==4?(w+1)/2:mode==8?w:w*2;
    if(stride<row||offset>b.size()||std::uint64_t(h-1)*stride+row>b.size()-offset)throw std::runtime_error("Invalid pixel extent");
    std::vector<Pixel> colors;
    if(mode!=16)for(unsigned i=0;i<(1u<<mode);++i)colors.push_back(psx_color(tex_le(b,palette+i*2,2)));
    Image im{w,h,{}};im.pixels.reserve(w*h);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        auto p=offset+std::size_t(y)*stride;
        im.pixels.push_back(mode==4?colors[(b[p+x/2]>>((x&1)*4))&15]:mode==8?colors[b[p+x]]:psx_color(tex_le(b,p+x*2,2)));
    }return im;
}
inline Image decode_tim(std::span<const std::uint8_t> b,unsigned palette=0){
    if(tex_le(b,0,4)!=16)throw std::runtime_error("TIM signature");
    auto flags=tex_le(b,4,4),mode=flags&7;
    if(mode>3)throw std::runtime_error("TIM mode");
    std::size_t p=8;unsigned w=0,h=0;std::size_t raw=0,clut=0;
    auto block=[&](){
        auto size=tex_le(b,p,4);w=tex_le(b,p+8,2);h=tex_le(b,p+10,2);
        if(size<12||size>b.size()-p||!w||!h||std::uint64_t(w)*h*2>size-12)throw std::runtime_error("Invalid TIM block");
        raw=p+12;p+=size;
    };
    if(flags&8){block();if(mode<2){unsigned n=mode==0?16:256;if(palette>=std::uint64_t(w)*h/n)throw std::runtime_error("Invalid CLUT");clut=raw+std::size_t(palette)*n*2;}}
    block();unsigned width=mode==0?w*4:mode==1?w*2:mode==2?w:w*2/3;
    if(!width||std::uint64_t(width)*h>16777216||(mode<2&&!clut))throw std::runtime_error("Invalid TIM image");
    Image im{width,h,{}};im.pixels.reserve(std::size_t(width)*h);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<width;++x){
        auto q=raw+std::size_t(y)*w*2;
        if(mode==0)im.pixels.push_back(psx_color(tex_le(b,clut+2*((b[q+x/2]>>((x&1)*4))&15),2)));
        else if(mode==1)im.pixels.push_back(psx_color(tex_le(b,clut+2*b[q+x],2)));
        else if(mode==2)im.pixels.push_back(psx_color(tex_le(b,q+2*x,2)));
        else im.pixels.push_back({b[q+3*x],b[q+3*x+1],b[q+3*x+2],255});
    }return im;
}
inline Image decode_shpp(std::span<const std::uint8_t> b,unsigned index=0){
    if(b.size()<16||tex_le(b,0,4)!=0x50504853||tex_le(b,4,4)!=b.size())throw std::runtime_error("SHPP header");
    auto count=tex_le(b,8,4);if(index>=count||count>(b.size()-16)/8)throw std::runtime_error("SHPP directory");
    std::vector<std::size_t> offsets;
    for(unsigned i=0;i<count;++i)offsets.push_back(tex_le(b,20+8*i,4));
    offsets.push_back(b.size());
    if(offsets[0]<16+8*count)throw std::runtime_error("SHPP offset");
    for(unsigned i=0;i<count;++i)if(offsets[i+1]<offsets[i]||offsets[i+1]-offsets[i]<16)throw std::runtime_error("SHPP offset");
    auto off=offsets[index],end=offsets[index+1];
    auto header=tex_le(b,off,4),w=tex_le(b,off+4,2),h=tex_le(b,off+6,2),mode=header&255,extent=header>>8;
    if(!w||!h||w>2048||h>2048)throw std::runtime_error("SHPP dimensions");
    if(mode==0x42){auto n=16+w*h*2;if((extent&&extent!=n)||n>end-off)throw std::runtime_error("SHPP direct extent");return raw_texture(b,w,h,w*2,off+16,16);}
    if(mode!=0x40&&mode!=0x41&&mode!=0xc0&&mode!=0xc1)throw std::runtime_error("SHPP mode");
    unsigned bpp=mode&1?8:4,colors=1u<<bpp;auto p=off+extent;
    if(extent<16||p>end||end-p<16+colors*2||b[p]!=0x23)throw std::runtime_error("SHPP palette extent");
    std::array<unsigned,5> expected{colors,1,colors,0,0};
    for(unsigned i=0;i<5;++i)if(tex_le(b,p+4+i*2,2)!=expected[i])throw std::runtime_error("SHPP palette header");
    auto src=b.subspan(off+16,extent-16);
    std::vector<std::uint8_t> plane(src.begin(),src.end());
    if(mode&128)plane=decode_refpack(plane).bytes;
    unsigned stride=((w*bpp+7)/8+1)/2*2,required=stride*h;
    if(plane.size()!=required&&plane.size()!=(required+7)/8*8&&plane.size()!=(required+15)/16*16)throw std::runtime_error("SHPP plane size");
    auto palette=plane.size();plane.insert(plane.end(),b.begin()+p+16,b.begin()+p+16+colors*2);
    return raw_texture(plane,w,h,stride,0,bpp,palette);
}
}

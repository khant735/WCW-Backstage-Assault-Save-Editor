#pragma once
#include "texture_core.hpp"
namespace wcw {
struct FontGlyph {unsigned code,width,height,x,y;int bearing_x,bearing_y,advance;};
struct FontAtlas {Image image;std::vector<FontGlyph> glyphs;};
inline FontAtlas decode_fntp(std::span<const std::uint8_t> b){
    if(b.size()<48||b[0]!='F'||b[1]!='N'||b[2]!='T'||b[3]!='P')throw std::runtime_error("FNTP header");
    auto declared=tex_le(b,4,4),version=tex_le(b,8,2),count=tex_le(b,10,2);
    auto offset=tex_le(b,20,4),unknown=tex_le(b,24,4),tex=tex_le(b,28,4);
    std::size_t end=32+11*count;
    if(version!=101||offset!=32||unknown||!count||tex!=((end+15)&~std::size_t(15))||tex>b.size()||b.size()-tex<16)throw std::runtime_error("FNTP directory");
    if(declared!=b.size()-(tex-end))throw std::runtime_error("FNTP length");
    for(auto i=end;i<tex;++i)if(b[i]!=0xad)throw std::runtime_error("FNTP alignment");
    unsigned w=tex_le(b,tex+4,2),h=tex_le(b,tex+6,2);
    auto pixels=std::size_t(w)*h;
    if(tex_le(b,tex,4)!=0x40||!w||w%4||!h||pixels>16777216||b.size()-tex-16!=pixels/2)throw std::runtime_error("FNTP atlas");
    FontAtlas out{{w,h,{}},{}};
    auto signed_byte=[](unsigned n){return n<128?int(n):int(n)-256;};
    for(unsigned i=0;i<count;++i){auto p=32+11*i;
        FontGlyph g{tex_le(b,p,2),b[p+2],b[p+3],tex_le(b,p+4,2),tex_le(b,p+6,2),signed_byte(b[p+8]),signed_byte(b[p+9]),signed_byte(b[p+10])};
        if(!g.width||!g.height||g.x+g.width>w||g.y+g.height>h)throw std::runtime_error("FNTP glyph rectangle");
        out.glyphs.push_back(g);}
    out.image.pixels.reserve(pixels);
    for(std::size_t i=tex+16;i<b.size();++i)for(unsigned shift:{0u,4u}){auto v=static_cast<std::uint8_t>(((b[i]>>shift)&15)*17);out.image.pixels.push_back({v,v,v,255});}
    return out;
}
inline Image font_preview(const FontAtlas& f,unsigned index=0){
    if(!index)return f.image;
    if(index>f.glyphs.size())throw std::runtime_error("FNTP glyph index");
    auto g=f.glyphs[index-1];Image out{g.width,g.height,{}};
    for(unsigned y=0;y<g.height;++y){auto p=f.image.pixels.begin()+(g.y+y)*f.image.width+g.x;out.pixels.insert(out.pixels.end(),p,p+g.width);}
    return out;
}
}

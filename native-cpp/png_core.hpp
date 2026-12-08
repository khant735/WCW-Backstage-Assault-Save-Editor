#pragma once
#include "texture_core.hpp"
#include <limits>
namespace wcw {
inline void png_be(Bytes& b,std::uint32_t v){for(int i=3;i>=0;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
inline std::uint32_t png_crc(std::span<const std::uint8_t> b){std::uint32_t c=0xffffffffu;for(auto v:b){c^=v;for(int i=0;i<8;++i)c=(c>>1)^((c&1)?0xedb88320u:0u);}return ~c;}
inline void png_chunk(Bytes& out,const char* type,std::span<const std::uint8_t> data){
    if(data.size()>0x7fffffffu)throw std::runtime_error("PNG chunk too large");
    png_be(out,static_cast<std::uint32_t>(data.size()));auto start=out.size();for(int i=0;i<4;++i)out.push_back(type[i]);out.insert(out.end(),data.begin(),data.end());auto crc=png_crc(std::span<const std::uint8_t>(out).subspan(start));png_be(out,crc);
}
inline Bytes encode_png(const Image& im){
    if(!im.width||!im.height||im.width>8192||im.height>8192||im.pixels.size()!=std::size_t(im.width)*im.height)throw std::runtime_error("Invalid PNG dimensions");
    Bytes raw;raw.reserve((std::size_t(im.width)*4+1)*im.height);
    for(unsigned y=0;y<im.height;++y){raw.push_back(0);for(unsigned x=0;x<im.width;++x){auto p=im.pixels[std::size_t(y)*im.width+x];raw.insert(raw.end(),p.begin(),p.end());}}
    Bytes z{0x78,0x01};std::uint32_t a=1,b=0;
    for(auto v:raw){a=(a+v)%65521;b=(b+a)%65521;}
    for(std::size_t p=0;p<raw.size();){auto n=static_cast<unsigned>(std::min<std::size_t>(65535,raw.size()-p));z.push_back(p+n==raw.size()?1:0);z.push_back(n&255);z.push_back(n>>8);auto inv=n^65535u;z.push_back(inv&255);z.push_back(inv>>8);z.insert(z.end(),raw.begin()+p,raw.begin()+p+n);p+=n;}
    png_be(z,(b<<16)|a);Bytes out{137,80,78,71,13,10,26,10},header;png_be(header,im.width);png_be(header,im.height);header.insert(header.end(),{8,6,0,0,0});png_chunk(out,"IHDR",header);png_chunk(out,"IDAT",z);png_chunk(out,"IEND",{});return out;
}
}

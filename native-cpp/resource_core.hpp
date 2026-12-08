#pragma once
#include "ea_decode.hpp"
#include "big_core.hpp"
#include <optional>
namespace wcw {
inline Bytes decode_dxt_candidate(std::span<const std::uint8_t> b) {
    if(b.size()<8 || b[0]!=0x18 || b[1]!=0xfb) throw std::runtime_error("DXT header");
    Reader r{b,2};auto size=r.be(3);r.take();auto width=r.be(2);
    if(!width||width%4||!size||size%(width*8)||b.size()-8<size/4)throw std::runtime_error("DXT dimensions");
    auto height=size/(width*2);Bytes out(size);
    constexpr std::array<unsigned,3> masks{0xf800,0x07e0,0x001f};
    auto blend=[&](unsigned a,unsigned c){unsigned v=0;for(auto m:masks)v+=((std::uint32_t(43690u*(a&m)+21846u*(c&m))>>16)&m);return v;};
    for(unsigned y=0;y<height;y+=4)for(unsigned x=0;x<width;x+=4){
        unsigned a=r.take();a|=r.take()<<8;unsigned c=r.take();c|=r.take()<<8;
        std::array<unsigned,4> p{a,c,0,0};
        if(a>c){p[2]=blend(a,c);p[3]=blend(c,a);}else for(auto m:masks)p[2]+=(((a&m)+(c&m))>>1)&m;
        for(auto& v:p)v=((v>>11)&31)|((v>>1)&0x3e0)|((v&31)<<10);
        for(unsigned j=0;j<4;++j){auto row=r.take();for(unsigned i=0;i<4;++i){auto v=p[(row>>(2*i))&3];auto off=((y+j)*width+x+i)*2;out[off]=static_cast<std::uint8_t>(v);out[off+1]=static_cast<std::uint8_t>(v>>8);}}
    }return out;
}
struct DecodedResource { Bytes bytes; std::string method; bool provisional; };
inline std::optional<DecodedResource> candidate_decode(std::span<const std::uint8_t> b) {
    if(b.size()<2)return std::nullopt;
    auto a=b[0],c=b[1];
    if(c==0xfb){
        if(a==0x10||a==0x11)return DecodedResource{decode_refpack(b).bytes,"RefPack",false};
        if(a>=0x30&&a<=0x35)return DecodedResource{decode_huffman(b),"Huffman/delta",true};
        if(a==0x46||a==0x47)return DecodedResource{decode_bpe(b),"BPE",true};
        if(a==0x18)return DecodedResource{decode_dxt_candidate(b),"DXT-style RGB555",true};
    }
    if(a==0x4a&&(c==0xfb||c==0x31))return DecodedResource{decode_rle(b),"RLE",true};
    return std::nullopt;
}
}

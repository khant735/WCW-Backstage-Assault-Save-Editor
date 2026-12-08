#pragma once
#include <cstdint>
#include <span>
#include <vector>
#include <stdexcept>
namespace wcw {
struct RefPackResult { std::vector<std::uint8_t> bytes; std::size_t consumed; };
inline RefPackResult decode_refpack(std::span<const std::uint8_t> b) {
    if(b.size()<2 || (b[0]!=0x10 && b[0]!=0x11) || b[1]!=0xfb)
        throw std::runtime_error("Unsupported RefPack header");
    std::size_t p=(b[0]&1)?5:2;
    if(b.size()<p+3) throw std::runtime_error("Truncated header");
    std::size_t size=(b[p]<<16)|(b[p+1]<<8)|b[p+2]; p+=3;
    std::vector<std::uint8_t> out; out.reserve(size);
    auto take=[&]() -> unsigned {
        if(p>=b.size()) throw std::runtime_error("Truncated RefPack input");
        return b[p++];
    };
    for(;;) {
        unsigned c=take(), length=0, dist=0, lit=0;
        if(c<0x80) {
            unsigned d=take(); lit=c&3; length=((c&0x1c)>>2)+3; dist=((c&0x60)<<3)+d+1;
        } else if(c<0xc0) {
            unsigned d=take(),e=take(); lit=d>>6; length=(c&63)+4; dist=((d&63)<<8)+e+1;
        } else if(c<0xe0) {
            unsigned d=take(),e=take(),f=take(); lit=c&3; length=((c&12)<<6)+f+5; dist=((c&16)<<12)+(d<<8)+e+1;
        } else if(c<0xfc) lit=((c&31)<<2)+4;
        else lit=c&3;
        if(lit+length>size-out.size()) throw std::runtime_error("RefPack output overflow");
        for(unsigned i=0;i<lit;++i) out.push_back(static_cast<std::uint8_t>(take()));
        if(c>=0xfc) break;
        if(length && dist>out.size()) throw std::runtime_error("Invalid backreference");
        for(unsigned i=0;i<length;++i) out.push_back(out[out.size()-dist]);
    }
    if(out.size()!=size) throw std::runtime_error("RefPack size mismatch");
    return {std::move(out),p};
}
}

#pragma once
#include "save_core.hpp"
#include <vector>
namespace wcw {
inline bool editable(std::size_t offset) {
    return offset>=0x200 && offset<0x2200 && offset!=0x200 && offset!=0x201 && offset!=0x500 && offset!=0x501;
}
inline void set_hex_byte(Save& data,std::size_t offset,unsigned value) {
    if(!editable(offset) || value>255) throw std::invalid_argument("Protected offset or invalid byte");
    data[offset]=static_cast<std::uint8_t>(value);
}
struct ByteDifference {
    std::size_t offset;
    std::uint8_t before,after,xor_bits;
};
inline std::vector<ByteDifference> diff(const Save& a,const Save& b) {
    std::vector<ByteDifference> result;
    for(std::size_t i=0;i<a.size();++i)
        if(a[i]!=b[i]) result.push_back({i,a[i],b[i],static_cast<std::uint8_t>(a[i]^b[i])});
    return result;
}
}

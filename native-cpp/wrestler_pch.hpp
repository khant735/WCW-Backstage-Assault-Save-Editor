#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
namespace wrestler_pch {
inline std::vector<std::string> names(std::span<const std::uint8_t> b) {
 auto read=[&](std::size_t p){if(p>b.size()||b.size()-p<4)throw std::runtime_error("KCHR bounds");return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8)|(std::uint32_t(b[p+2])<<16)|(std::uint32_t(b[p+3])<<24);};
 if(read(0)!=0x5248434b||read(4)!=64||read(8)!=508)throw std::runtime_error("KCHR header");
 constexpr std::size_t base=0x7f10;
 if(b.size()<base)throw std::runtime_error("KCHR string table");
 std::vector<std::string> out;
 for(unsigned i=0;i<64;++i){auto off=read(12+508*i+4);if(off>=b.size()-base)throw std::runtime_error("KCHR name offset");auto first=b.begin()+base+off;auto last=std::find(first,b.end(),0);if(last==b.end()||last==first)throw std::runtime_error("KCHR name");out.emplace_back(first,last);}
 return out;
}
}

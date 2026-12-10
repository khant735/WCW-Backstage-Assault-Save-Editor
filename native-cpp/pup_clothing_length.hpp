#pragma once
#include <cstdint>
#include <span>
#include <stdexcept>
namespace wcw {
// FLUFF.OVR loaded at 800B1B20; original routine 800EB714.
inline unsigned clothing_length_selector(std::span<const std::uint8_t> fluff,unsigned selection){
 constexpr unsigned boundaries=0x8010fc44-0x800b1b20;
 constexpr unsigned lengths=0x8010fc74-0x800b1b20;
 if(selection>255 || fluff.size()<lengths+256)throw std::runtime_error("Clothing length table bounds");
 unsigned length=selection==0x4e?36:fluff[lengths+selection];
 unsigned target=(128u-length)&255u;
 for(unsigned i=0;i<11;++i)if(target>=fluff[boundaries+i])return i;
 return 10;
}
inline unsigned clothing_row_boundary(std::span<const std::uint8_t> fluff,unsigned selector){
 constexpr unsigned offset=0x8010fc44-0x800b1b20;
 if(selector>=11 || fluff.size()<offset+11)throw std::runtime_error("Clothing boundary table bounds");
 return fluff[offset+selector];
}
}

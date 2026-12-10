#pragma once
#include <array>
#include <cstdint>
namespace wcw {
// FLUFF.OVR 800ECB00: signed-byte adjustment, unsigned range check.
// Only RGB is defined by this routine; fourth output byte is not initialized.
constexpr std::array<std::uint8_t,3> pup_target_rgb(
 std::array<std::uint8_t,3> source,std::array<std::uint8_t,3> target,
 std::uint8_t adjustment){
 int delta=adjustment<128?adjustment:int(adjustment)-256;
 int lum=(29*source[0]+60*source[1]+11*source[2])/100;
 int scale=lum+delta;
 if(scale<0||scale>255)scale=255;
 for(auto& c:target)c=static_cast<std::uint8_t>(unsigned(c)*unsigned(scale)/255);
 return target;
}
// 800ECF4C..800ECFA4: zero check precedes removal of bit 15.
constexpr std::uint16_t pup_pack_adjusted(std::array<std::uint8_t,3> rgb,std::uint8_t flag){
 unsigned packed=(rgb[0]>>3)|((rgb[1]>>3)<<5)|((rgb[2]>>3)<<10)|((flag&1u)<<15);
 return static_cast<std::uint16_t>((packed?packed:0x421u)&0x7fffu);
}
static_assert(pup_target_rgb({0,0,0},{255,128,0},255)==std::array<std::uint8_t,3>{255,128,0});
static_assert(pup_pack_adjusted({0,0,0},0)==0x421);
static_assert(pup_pack_adjusted({0,0,0},1)==0);
static_assert(pup_pack_adjusted({255,255,255},1)==0x7fff);
}

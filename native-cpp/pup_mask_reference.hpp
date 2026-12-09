#pragma once
#include <array>
#include <cstdint>
#include <span>
namespace wcw {
using PupMaskReference = std::array<std::uint8_t,4>;
// FLUFF.OVR 800EC39C..800EC49C. Inputs must already be remapped.
inline PupMaskReference pup_mask_reference(
 const std::array<std::uint16_t,256>& palette,
 const std::array<std::uint8_t,256>& mask,
 std::span<const std::uint8_t> pixels,
 PupMaskReference previous){
 std::array<std::uint64_t,256> histogram{};
 for(auto i:pixels)++histogram[i];
 unsigned best=0;std::uint64_t max=0;
 for(unsigned i=1;i<256;++i)
  if(mask[i]&&histogram[i]>max){max=histogram[i];best=i;}
 if(!best)return previous;
 auto c=palette[best];
 return {std::uint8_t((c&31)<<3),std::uint8_t((c>>2)&248),
         std::uint8_t((c>>7)&248),std::uint8_t(c>>15)};
}
}

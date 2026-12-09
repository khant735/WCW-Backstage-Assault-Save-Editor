#pragma once
#include <cstdint>
#include <array>
namespace wcw {
// FLUFF.OVR 800EC6C8, 800EC6F0, 800EC748.
constexpr std::uint8_t pup_brightness_channel(std::uint8_t c,std::uint8_t b){
 unsigned v=b;
 if(v==128)return c;
 if(v<128){v+=v*(128-v)/256;return static_cast<std::uint8_t>(unsigned(c)*v/128);}
 unsigned d=v-128;
 v-=d*(128-d)/256;
 unsigned out=(unsigned(c)*(255-v)+255*(v-128))/128;
 return static_cast<std::uint8_t>(out>255?255:out);
}
constexpr std::array<std::uint8_t,4> pup_brightness(std::array<std::uint8_t,4> c,std::uint8_t b){
 for(unsigned i=0;i<3;++i)c[i]=pup_brightness_channel(c[i],b);
 return c;
}
// 800EC658: unsigned reciprocal multiplication implements division by 100.
constexpr unsigned pup_luminance(std::array<std::uint8_t,4> c){
 return (29u*c[0]+60u*c[1]+11u*c[2])/100;
}
}

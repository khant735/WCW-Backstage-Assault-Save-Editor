#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <algorithm>
namespace wcw {
using PupPalette=std::array<uint16_t,256>;
struct PupTexture {
 unsigned width,height;
 std::vector<uint8_t> indices;
 PupPalette palette;
};
inline PupTexture decodePup(const std::vector<uint8_t>& raw){
 auto u16=[&](size_t p){return uint16_t(raw[p]|(uint16_t(raw[p+1])<<8));};
 if(raw.size()<0x550||raw[0]>3||raw[0x310]!='S'||raw[0x311]!='H'||raw[0x312]!='P'||raw[0x313]!='P')
  throw std::invalid_argument("Invalid PUP wrapper");
 unsigned w=u16(0x334),h=u16(0x336);
 uint64_t n=uint64_t(w)*h;
 uint32_t header=uint32_t(u16(0x330))|(uint32_t(u16(0x332))<<16);
 if(!w||!h||n>0xffffef||header!=((n+16)<<8|0x41)||raw.size()!=0x340+n+528||raw[0x340+n]!=0x23)
  throw std::invalid_argument("Invalid PUP bounds");
 PupTexture t{w,h,{},{}};
 t.indices.assign(raw.begin()+0x340,raw.begin()+0x340+n);
 for(unsigned i=0;i<256;++i)t.palette[i]=u16(0x350+n+2*i);
 return t;
}
inline PupPalette decodePupPalette(const std::vector<uint8_t>& raw){
 if(raw.size()!=512)throw std::invalid_argument("Invalid skin palette length");
 PupPalette p{};
 for(unsigned i=0;i<256;++i)p[i]=uint16_t(raw[2*i]|(uint16_t(raw[2*i+1])<<8));
 return p;
}
// Match src/roster_skin.py: green sentinel for overlays, zero for base,
// native near-black promotion when using external skin or overlay palette.
inline std::vector<uint8_t> renderPup(const PupTexture& t,const PupPalette* external=nullptr,bool overlay=false,bool recoloured=false){
 if(!t.width||!t.height||uint64_t(t.width)*t.height!=t.indices.size())throw std::invalid_argument("PUP dimensions");
 if(!overlay&&external&&*std::max_element(t.indices.begin(),t.indices.end())>=32)
  throw std::invalid_argument("Skin index outside native range");
 const auto& palette=external?*external:t.palette;
 std::array<std::array<uint8_t,4>,256> colors{};
 for(unsigned i=0;i<256;++i){
  uint16_t word=palette[i],alphaWord=recoloured?t.palette[i]:word;
  bool transparent=overlay?(alphaWord==0x03e0||alphaWord==0x83e0):word==0;
  if(!recoloured&&(overlay||external)&&((word&0x7fff)&~0x0421)==0){word=0x0421;transparent=false;}
  for(unsigned k=0;k<3;++k)colors[i][k]=uint8_t(((word>>(5*k))&31)*255/31);
  colors[i][3]=transparent?0:255;
 }
 std::vector<uint8_t> rgba;rgba.reserve(t.indices.size()*4);
 for(auto i:t.indices)rgba.insert(rgba.end(),colors[i].begin(),colors[i].end());
 return rgba;
}
}

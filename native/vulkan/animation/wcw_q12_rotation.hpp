#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>
namespace wcw {
using TrigTable = std::array<std::array<int16_t,2>,4096>;
using Rotation = std::array<std::array<int16_t,3>,3>;
inline int q12(int a,int b) { int p=a*b; return p>=0?p/4096:-((-p+4095)/4096); }
// Original 800495EC–80049748: scale identity then multiply base by its columns.
// Restricted to nonnegative normalization with representable Q12 diagonal.
inline Rotation scaledBaseRotation(const Rotation& base,int32_t normalizationQ16) {
 if(normalizationQ16<0 || normalizationQ16>524287)
  throw std::invalid_argument("Normalization outside supported Q12 range");
 const int scale=normalizationQ16/16;
 Rotation out{};
 for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
  int64_t p=int64_t(base[i][j])*scale;
  int64_t v=p>=0?p/4096:-((-p+4095)/4096);
  if(v>32767)v=32767;
  if(v<-32768)v=-32768;
  out[i][j]=static_cast<int16_t>(v);
 }
 return out;
}
// SLUS_012.74 0x80058280: signed input angles, table entries sin/cos.
inline Rotation rotation(int16_t x,int16_t y,int16_t z,const TrigTable& t) {
 auto trig=[&](int a){auto v=t[(a<0?-a:a)&4095]; if(a<0)v[0]=-v[0]; return v;};
 auto [sx,cx]=trig(x); auto [sy,cy]=trig(y); auto [sz,cz]=trig(z);
 int A=q12(cz,sy), B=q12(cz,sx), C=q12(cz,cx);
 int D=q12(sz,sy), E=q12(sz,sx), F=q12(sz,cx);
 return {{{int16_t(q12(cx,cy)),int16_t(q12(cx,D)-B),int16_t(q12(cx,A)+E)},
 {int16_t(q12(sx,cy)),int16_t(q12(sx,D)+C),int16_t(q12(sx,A)-F)},
 {int16_t(-sy),int16_t(q12(cy,sz)),int16_t(q12(cy,cz))}}};
}
}

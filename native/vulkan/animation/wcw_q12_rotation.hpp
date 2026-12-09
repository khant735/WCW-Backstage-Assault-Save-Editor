#pragma once
#include <array>
#include <cstdint>
namespace wcw {
using TrigTable = std::array<std::array<int16_t,2>,4096>;
using Rotation = std::array<std::array<int16_t,3>,3>;
inline int q12(int a,int b) { int p=a*b; return p>=0?p/4096:-((-p+4095)/4096); }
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

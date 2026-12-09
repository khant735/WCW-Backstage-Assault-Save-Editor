#pragma once
#include "wcw_q12_rotation.hpp"
namespace wcw {
// SLUS_012.74 0x80057860, preserving intermediate Q12 shifts.
inline Rotation skeletalRotation(int16_t x,int16_t y,int16_t z,const TrigTable& t) {
 auto trig=[&](int a){auto v=t[(a<0?-a:a)&4095]; if(a<0)v[0]=-v[0]; return v;};
 auto [sx,cx]=trig(x); auto [sy,cy]=trig(y); auto [sz,cz]=trig(z);
 int a=q12(sx,sy), b=q12(cx,sy);
 return {{{int16_t(q12(cy,cz)),int16_t(q12(a,cz)-q12(sz,cx)),int16_t(q12(b,cz)+q12(sx,sz))},
 {int16_t(q12(sz,cy)),int16_t(q12(a,sz)+q12(cx,cz)),int16_t(q12(b,sz)-q12(sx,cz))},
 {int16_t(-sy),int16_t(q12(sx,cy)),int16_t(q12(cx,cy))}}};
}
}

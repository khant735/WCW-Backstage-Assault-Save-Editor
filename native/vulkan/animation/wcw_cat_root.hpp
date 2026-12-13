#pragma once
#include "wcw_cat_native.hpp"
#include "wcw_q12_rotation.hpp"
#include <array>
#include <limits>
namespace wcw {
using CatRootPosition=std::array<int32_t,3>;
// SLUS_012.74 80047F38..80047F40 stores arithmetic(value >> 5);
// 80048B20..80048B70 multiplies by 0xA1999, shifts right by 16,
// and writes a signed halfword. Retain PS1 integer rounding and wrap,
// not floating point scaling.
inline int32_t cat_root_component(int32_t raw){
    const int64_t v=raw;
    const int64_t q=v>=0?v/32:-((-v+31)/32);
    uint32_t product=uint32_t(q*0xA1999);
    int64_t signed_product=product<0x80000000u?product:int64_t(product)-0x100000000LL;
    int64_t scaled=signed_product>=0?signed_product/65536:-((-signed_product+65535)/65536);
    auto low=uint32_t(scaled)&0xffff;
    return low<0x8000?int32_t(low):int32_t(low)-65536;
}
inline std::array<size_t,3> cat_root_channels(const CatNative& cat){
    constexpr size_t missing=std::numeric_limits<size_t>::max();
    std::array<size_t,3> result{missing,missing,missing};
    for(size_t i=0;i<cat.channels().size();++i){
        auto w=cat.channels()[i].word;
        if(((w>>23)&3)!=1)continue;
        unsigned group=w>>27,axis=(w>>25)&3;
        if(group!=26||axis>=3||result[axis]!=missing)throw std::runtime_error("Unexpected CAT translation channel");
        result[axis]=i;
    }
    for(auto i:result)if(i==missing)throw std::runtime_error("Missing CAT translation axis");
    return result;
}
inline CatRootPosition sample_cat_root(const CatNative& cat,const std::array<size_t,3>& channels,uint32_t tick){
    CatRootPosition p{};
    for(unsigned i=0;i<3;++i)p[i]=cat_root_component(cat.sample(channels[i],tick));
    return p;
}
// GAME.OVR 800C8D4C..800C8EA8: query a translated position relative
// to the current actor position and the runtime yaw correction (+0x0e in
// the animation object). This is a position query, not the grapple state
// machine. The zero-time branch returns the current position unchanged.
inline int32_t cat_wrap_s16(int64_t v){
    auto low=uint32_t(v)&0xffff;
    return low<0x8000?int32_t(low):int32_t(low)-65536;
}
inline CatRootPosition cat_world_position_query(const CatRootPosition& actor,
    int32_t actor_yaw,int32_t yaw_correction,const CatRootPosition& root,uint32_t tick,const TrigTable& trig){
    if(!tick)return actor;
    const auto angle=uint32_t(-int64_t(actor_yaw)-yaw_correction)&4095;
    const auto sn=trig[angle][0],cs=trig[angle][1];
    // 800C8DCC/800C8DD0 negate X and Z, then 800C8E58 uses a
    // pure Y-axis Q12 rotation (SLUS 80043E58 -> 80057FE0).
    const int32_t x=cat_wrap_s16(-int64_t(root[0])),z=cat_wrap_s16(-int64_t(root[2]));
    auto floor12=[](int64_t v){return v>=0?v/4096:-((-v+4095)/4096);};
    return {cat_wrap_s16(actor[0]+floor12(int64_t(cs)*x+int64_t(sn)*z)),
            cat_wrap_s16(int64_t(actor[1])+root[1]),
            cat_wrap_s16(actor[2]+floor12(-int64_t(sn)*x+int64_t(cs)*z))};
}
}

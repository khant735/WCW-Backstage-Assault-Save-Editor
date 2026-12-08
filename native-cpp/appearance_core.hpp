#pragma once
#include "caw_core.hpp"
#include <algorithm>
namespace wcw {
struct Group { int count,n,flag; std::size_t selector,param; };
inline constexpr std::array<Group,40> groups{{
    {8,0,0,0x171,0x1a0},
    {15,1,0,0x172,0x1ac},
    {102,2,0,0x173,0x1b8},
    {32,1,0,0x174,0x1c4},
    {17,2,0,0x17a,0x20c},
    {39,3,0,0x176,0x1dc},
    {6,2,0,0x179,0x200},
    {13,1,0,0x177,0x1e8},
    {30,0,0,0x197,0x368},
    {37,2,0,0x182,0x26c},
    {30,2,0,0x181,0x260},
    {45,1,0,0x175,0x1d0},
    {10,2,0,0x178,0x1f4},
    {88,2,0,0x17b,0x218},
    {13,3,0,0x17e,0x23c},
    {19,2,0,0x17f,0x248},
    {14,2,0,0x17d,0x230},
    {1,0,0,0x180,0x254},
    {21,1,0,0x17c,0x224},
    {22,0,0,0x199,0x380},
    {2,0,0,0x193,0x338},
    {1,0,1,0x192,0x32c},
    {16,3,0,0x188,0x2b4},
    {17,1,0,0x187,0x2a8},
    {6,1,0,0x186,0x29c},
    {6,2,0,0x185,0x290},
    {53,1,0,0x183,0x278},
    {25,1,0,0x184,0x284},
    {135,3,0,0x189,0x2c0},
    {14,2,0,0x18a,0x2cc},
    {16,2,0,0x18c,0x2e4},
    {1,0,1,0x194,0x344},
    {3,0,0,0x18b,0x2d8},
    {4,0,0,0x195,0x350},
    {27,1,0,0x18d,0x2f0},
    {25,1,0,0x18e,0x2fc},
    {12,1,0,0x18f,0x308},
    {12,1,0,0x190,0x314},
    {78,2,0,0x191,0x320},
    {7,0,0,0x198,0x374}
}};
inline const Group& group_at(int g) {
    if(g<0 || g>=40) throw std::invalid_argument("Invalid group");
    return groups[g];
}
inline void set_appearance_selector(Save& data,int slot,int g,int value) {
    auto v=caw_values(data,slot); require_editable(v);
    auto r=group_at(g);
    if(g==0 || value<0 || value>=r.count) throw std::invalid_argument("Invalid selector");
    data[v.base+r.selector]=static_cast<std::uint8_t>(value);
}
inline void set_colour_parameter(Save& data,int slot,int g,int index,const std::array<std::uint8_t,4>& values) {
    auto v=caw_values(data,slot); require_editable(v);
    auto r=group_at(g);
    if(g==0 || g==21 || g==31 || index<0 || index>=r.n || data[v.base+r.selector]>=r.count)
        throw std::invalid_argument("Protected or unmapped parameter");
    std::copy(values.begin(),values.end(),data.begin()+v.base+r.param+4*index);
}
inline void import_costume_preset(Save& data,int slot,int wrestler,int costume,std::span<const std::uint8_t> blob) {
    auto v=caw_values(data,slot); require_editable(v);
    if(wrestler<0 || wrestler>=64 || costume<0 || costume>=4 || blob.size()!=64*984)
        throw std::invalid_argument("Invalid preset database or ID");
    auto src=blob.subspan(wrestler*984+costume*246,246);
    auto staged=data;
    std::size_t cursor=40;
    constexpr std::array<std::array<std::uint8_t,4>,3> special{{{0x94,0x10,0x10,0},{0x29,0x52,0xd6,0x80},{5,0x17,4,0}}};
    for(std::size_t i=0;i<groups.size();++i) {
        auto r=groups[i]; auto value=src[i];
        if(value!=255 && value>=r.count) throw std::invalid_argument("Invalid preset selector");
        staged[v.base+r.selector]=value==255?0:value;
        for(int j=0;j<r.n;++j) {
            if(cursor+4>244) throw std::invalid_argument("Invalid parameter count");
            std::array<std::uint8_t,4> p{};
            std::copy_n(src.begin()+cursor,4,p.begin()); cursor+=4;
            if(std::find(special.begin(),special.end(),p)!=special.end()) p.fill(0);
            std::copy(p.begin(),p.end(),staged.begin()+v.base+r.param+4*j);
        }
    }
    if(cursor!=244) throw std::invalid_argument("Invalid parameter count");
    staged[v.base+0x192]=staged[v.base+0x194]=10;
    for(auto r:groups) if(r.flag) {
        if(cursor>=src.size()) throw std::invalid_argument("Invalid trailing fields");
        if(r.selector==0x192 || r.selector==0x194)
            staged[v.base+r.selector]=static_cast<std::uint8_t>(10-src[cursor]);
        ++cursor;
    }
    if(cursor!=246) throw std::invalid_argument("Invalid trailing fields");
    data=staged;
}
inline void set_appearance_with_defaults(Save& data,int slot,int g,int value,std::span<const std::uint8_t> blob) {
    auto v=caw_values(data,slot); require_editable(v);
    auto r=group_at(g);
    if(g==0 || r.flag || value<0 || value>=r.count) throw std::invalid_argument("Invalid or protected selector");
    std::size_t total=0, offset=0;
    for(int i=0;i<40;++i) {
        if(i==g) offset=total;
        total+=groups[i].count*groups[i].n*4;
    }
    if(blob.size()!=total) throw std::invalid_argument("Invalid default database");
    auto params=blob.subspan(offset+value*r.n*4,r.n*4);
    data[v.base+r.selector]=static_cast<std::uint8_t>(value);
    std::copy(params.begin(),params.end(),data.begin()+v.base+r.param);
}
inline void copy_appearance_groups(Save& data,int slot,const Save& source,int source_slot,std::span<const int> selected,bool parameters=true) {
    auto t=caw_values(data,slot), s=caw_values(source,source_slot);
    require_editable(t); require_editable(s);
    auto staged=data;
    for(int g:selected) {
        auto r=group_at(g);
        auto value=source[s.base+r.selector];
        if(g==0 || g==21 || g==31 || value>=r.count) throw std::invalid_argument("Protected or invalid source selector");
        staged[t.base+r.selector]=value;
        if(parameters) std::copy_n(source.begin()+s.base+r.param,r.n*4,staged.begin()+t.base+r.param);
    }
    data=staged;
}
}

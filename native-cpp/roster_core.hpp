#pragma once
#include "save_core.hpp"
#include <algorithm>
namespace wcw {
// Derived from resources/WCW_wrestler_database.csv, attributes 1 through 7.
inline constexpr std::array<int,64> bonus_caps{29,30,25,28,16,17,25,25,21,18,16,32,20,20,20,20,20,28,13,28,27,33,29,29,21,28,22,33,23,28,18,28,28,24,27,20,21,25,23,12,25,17,19,21,21,21,20,17,18,28,18,26,25,25,17,13,24,28,17,33,33,21,18,28};
inline constexpr std::array<int,12> costume_groups{4,5,12,18,19,34,37,39,40,41,48,50};
// FLUFF lock identifiers use costume-name order. wrestler.pch +0x1F6
// maps the roster rows in resources/unlocks/costume_locks.csv to these IDs.
inline int costume_roster_index(int group) {
    constexpr std::array<int,12> rows{4,5,23,29,30,45,47,49,51,52,58,60};
    auto it=std::find(costume_groups.begin(),costume_groups.end(),group);
    if(it==costume_groups.end())throw std::invalid_argument("Unknown costume group");
    return rows[static_cast<std::size_t>(it-costume_groups.begin())];
}
inline void set_bonus(Save& data,int index,int value) {
    if(index<0 || index>=63 || value<0 || value>bonus_caps[index])
        throw std::invalid_argument("Invalid or protected bonus value");
    data[0x439+index]=static_cast<std::uint8_t>(value);
}
inline void set_costume_locked(Save& data,int index,bool locked) {
    if(std::find(costume_groups.begin(),costume_groups.end(),index)==costume_groups.end())
        throw std::invalid_argument("Unknown costume group");
    auto& b=data[0x288+index/8];
    const unsigned mask=1u<<(index%8);
    b=static_cast<std::uint8_t>((b&~mask)|(locked?mask:0u));
}
}

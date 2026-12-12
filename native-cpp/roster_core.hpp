#pragma once
#include "save_core.hpp"
#include <algorithm>
namespace wcw {
// Derived from resources/WCW_wrestler_database.csv, attributes 1 through 7.
inline constexpr std::array<int,64> bonus_caps{29,30,25,28,16,17,25,25,21,18,16,32,20,20,20,20,20,28,13,28,27,33,29,29,21,28,22,33,23,28,18,28,28,24,27,20,21,25,23,12,25,17,19,21,21,21,20,17,18,28,18,26,25,25,17,13,24,28,17,33,33,21,18,28};
inline constexpr std::array<int,12> costume_groups{4,5,12,18,19,34,37,39,40,41,48,50};
// USA wrestler.pch +0x1F6 -> runtime +0x1A (FLUFF 800BEDF0).
// The character and costume tests take this ID, not the archive row.
inline constexpr std::array<int,64> roster_lock_ids{
    0,32,1,3,4,5,28,36,6,7,29,8,59,60,61,62,
    63,2,54,9,10,13,11,12,14,15,16,55,17,18,19,20,
    21,22,23,24,25,26,27,56,30,57,31,58,33,34,35,37,
    38,39,42,40,41,43,44,45,46,47,48,49,50,51,52,53,
};
inline void set_roster_locked(Save& data,int row,bool locked) {
    if(row<0||row>=64)throw std::invalid_argument("Invalid roster row");
    set_wrestler_locked(data,roster_lock_ids[row],locked);
}
inline int costume_roster_index(int group) {
    if(std::find(costume_groups.begin(),costume_groups.end(),group)==costume_groups.end())
        throw std::invalid_argument("Unknown costume group");
    auto it=std::find(roster_lock_ids.begin(),roster_lock_ids.end(),group);
    if(it==roster_lock_ids.end())throw std::invalid_argument("Missing roster row");
    return static_cast<int>(it-roster_lock_ids.begin());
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

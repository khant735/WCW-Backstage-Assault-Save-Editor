#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
namespace wcw {
using Save = std::array<std::uint8_t, 16384>;
inline std::uint16_t crc16(std::span<const std::uint8_t> data) {
    std::uint16_t crc = 0xFBEA;
    for (auto value : data) {
        crc ^= value;
        for (int i=0;i<8;++i)
            crc = static_cast<std::uint16_t>((crc >> 1) ^ ((crc & 1) ? 0xA001 : 0));
    }
    return crc;
}
inline constexpr std::array<std::array<std::size_t,2>,2> regions{{{0x200,0x280},{0x500,0x2200}}};
inline void repair(Save& data) {
    for (auto r : regions) {
        auto crc = crc16(std::span<const std::uint8_t>(data).subspan(r[0]+2,r[1]-r[0]-2));
        data[r[0]]=static_cast<std::uint8_t>(crc);
        data[r[0]+1]=static_cast<std::uint8_t>(crc>>8);
    }
}
inline void set_setting(Save& data,int index,int value) {
    if(index<0 || index>=4 || value<0 || value>16) throw std::invalid_argument("Invalid setting");
    data[0x208+index]=static_cast<std::uint8_t>(value);
    data[0x204+index]=static_cast<std::uint8_t>(value*127/16);
}
inline void set_option(Save& data,int index,bool enabled) {
    if(index<0 || index>1) throw std::invalid_argument("Invalid option");
    const unsigned mask=1u<<index;
    data[0x20C]=static_cast<std::uint8_t>((data[0x20C]&~mask)|(enabled?mask:0u));
}
inline void set_wrestler_locked(Save& data,int index,bool locked) {
    if(index<0 || index>=64) throw std::invalid_argument("Invalid wrestler ID");
    auto& b=data[0x280+index/8];
    const unsigned mask=1u<<(index%8);
    b=static_cast<std::uint8_t>((b&~mask)|(locked?mask:0u));
}
inline void unlock_arena(Save& data,int index) {
    if(index<0 || index>=7) throw std::invalid_argument("Invalid arena");
    data[0x292]=static_cast<std::uint8_t>(data[0x292]&~(1u<<index));
}
}

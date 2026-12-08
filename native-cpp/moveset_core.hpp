#pragma once
#include "caw_core.hpp"
#include <algorithm>
namespace wcw {
inline std::size_t moveset_base(const Save& data,int slot) {
    auto v=caw_values(data,slot); require_editable(v); return v.base+0x36;
}
inline std::array<std::uint8_t,310> get_moveset(const Save& data,int slot) {
    std::array<std::uint8_t,310> out{};
    std::copy_n(data.begin()+moveset_base(data,slot),out.size(),out.begin());
    return out;
}
inline void set_moveset(Save& data,int slot,std::span<const std::uint8_t> payload) {
    auto base=moveset_base(data,slot);
    if(payload.size()!=308 && payload.size()!=310) throw std::invalid_argument("Expected 308 or 310 bytes");
    std::array<std::uint8_t,310> staged{};
    std::copy(payload.begin(),payload.end(),staged.begin());
    std::copy_n(staged.begin(),payload.size(),data.begin()+base);
}
inline void import_moveset(Save& data,int slot,int wrestler,std::span<const std::uint8_t> blob) {
    if(wrestler<0 || wrestler>=64 || blob.size()!=64*310) throw std::invalid_argument("Invalid moveset database");
    set_moveset(data,slot,blob.subspan(wrestler*310,310));
}
}

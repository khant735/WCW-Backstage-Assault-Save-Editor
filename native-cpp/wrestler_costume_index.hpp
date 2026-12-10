#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
namespace wrestler_pch {
inline std::array<unsigned,64> costume_indices(std::span<const std::uint8_t> b) {
 if(b.size()<12+64*508 || b[0]!=0x4b || b[1]!=0x43 || b[2]!=0x48 || b[3]!=0x52 || b[4]!=64 || b[5] || b[6] || b[7] || b[8]!=0xfc || b[9]!=1 || b[10] || b[11]) throw std::runtime_error("KCHR header");
 std::array<unsigned,64> out{}; std::array<bool,64> seen{};
 for(unsigned i=0;i<64;++i){unsigned v=b[12+508*i+0x1f6];if(v>=64 || seen[v])throw std::runtime_error("KCHR costume index permutation");seen[v]=true;out[i]=v;}
 return out;
}
// Verified against all 64 original DATA.BIG wrestler.pch records and 11 costume-name anchors in FLUFF.OVR. This maps roster order to costume-name table order, not archive IDs.
}

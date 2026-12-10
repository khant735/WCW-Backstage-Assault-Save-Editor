#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#include <stdexcept>
#include <utility>
namespace wcw {
struct IndexedDescriptor {unsigned selection,start,last,flags;std::string family;};
inline std::vector<std::vector<IndexedDescriptor>> indexed_descriptors(std::span<const std::uint8_t> b){
 constexpr std::array<unsigned,12> offsets{0x5d138,0x5d2b0,0x5d428,0x5d444,0x5d558,0x5d654,0x5d750,0x5d84c,0x5d948,0x5da44,0x5dbbc,0x5dd34};
 constexpr std::array<unsigned,12> counts{15,15,1,11,10,10,10,10,10,15,15,6};
 std::vector<std::vector<IndexedDescriptor>> out;
 for(unsigned r=0;r<12;++r){std::vector<IndexedDescriptor> row;
 for(unsigned i=0;i<counts[r];++i){auto p=offsets[r]+25*i;if(p+25>b.size())throw std::runtime_error("Descriptor bounds");
 std::string name;for(unsigned j=4;j<12&&b[p+j];++j)name+=char(b[p+j]);
 row.push_back({b[p],b[p+1],b[p+2],b[p+3],name});}
 out.push_back(std::move(row));}
 if(out[0][0].family!="skint0"||out[2][0].family!="hair_0"||out[11][1].family!="boots0")throw std::runtime_error("Descriptor signature");
 return out;
}
}

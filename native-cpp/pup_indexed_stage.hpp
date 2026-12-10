#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>
namespace wcw {
struct PupIndexedStage {
 std::array<std::uint16_t,256> palette{};
 std::vector<std::array<std::uint8_t,256>> masks;
 std::vector<std::uint8_t> pixels;
 std::array<std::uint64_t,256> histogram{};
};
// FLUFF.OVR EC100..EC398. last is inclusive, not a count.
inline PupIndexedStage remap_pup_stage(PupIndexedStage in,unsigned start,unsigned last){
 if(start>255||last>255)throw std::invalid_argument("PUP palette range");
 PupIndexedStage out;out.palette[0]=0x83e0;
 std::array<int,256> map;map.fill(-1);
 for(unsigned i=0;i<=last;++i){auto c=in.palette[i];
 if(c==0x03e0||c==0x83e0){map[i]=0;continue;}
 if(start>255)throw std::invalid_argument("PUP palette overflow");
 map[i]=start;out.palette[start++]=c;
 }
 for(auto& c:out.palette)if((c&31)<2&&((c>>5)&31)<2&&((c>>10)&31)<2)c=0x421;
 for(const auto& m:in.masks){std::array<std::uint8_t,256> n{};for(unsigned i=0;i<=last;++i)n[map[i]]=m[i];out.masks.push_back(n);}
 for(auto i:in.pixels){if(map[i]<0)throw std::invalid_argument("PUP pixel outside palette range");auto j=static_cast<std::uint8_t>(map[i]);out.pixels.push_back(j);++out.histogram[j];}
 return out;
}
}

#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <string>
#include <stdexcept>
#include <algorithm>

namespace wcw {
struct OriginalLayerDescriptor {
    std::array<uint8_t,25> raw{};
    uint8_t selection() const { return raw[0]; }
    uint8_t start() const { return raw[1]; }
    uint8_t count() const { return raw[2]; }
    uint8_t flags() const { return raw[3]; }
    std::string prefix() const {
        auto end=std::find(raw.begin()+4,raw.begin()+12,uint8_t{0});
        return std::string(raw.begin()+4,end);
    }
};
using OriginalRegionDescriptors = std::array<std::vector<OriginalLayerDescriptor>,12>;
inline OriginalRegionDescriptors decodeOriginalRegionDescriptors(const std::vector<uint8_t>& overlay) {
    constexpr std::array<size_t,12> offsets{{0x5d138,0x5d2b0,0x5d428,0x5d444,0x5d558,0x5d654,0x5d750,0x5d84c,0x5d948,0x5da44,0x5dbbc,0x5dd34}};
    constexpr std::array<size_t,12> counts{{15,15,1,11,10,10,10,10,10,15,15,6}};
    OriginalRegionDescriptors result;
    for(size_t r=0;r<offsets.size();++r) {
        if(offsets[r]>overlay.size() || counts[r]*25>overlay.size()-offsets[r])
            throw std::runtime_error("Truncated FLUFF region descriptors");
        for(size_t i=0;i<counts[r];++i) {
            OriginalLayerDescriptor d;
            std::copy_n(overlay.begin()+offsets[r]+25*i,25,d.raw.begin());
            if(unsigned(d.start())+d.count()>256)
                throw std::runtime_error("Invalid FLUFF palette range");
            result[r].push_back(d);
        }
    }
    if(result[0][0].prefix()!="skint0" || result[11][1].prefix()!="boots0" ||
       result[11][1].start()!=85 || result[11][1].count()!=25)
        throw std::runtime_error("Unsupported FLUFF descriptor layout");
    return result;
}
}

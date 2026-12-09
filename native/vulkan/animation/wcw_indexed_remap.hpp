#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>
namespace wcw {
// Observed CAW feet-layer policy. Caller supplies original descriptor range.
struct IndexedLayerRemap {
    std::array<uint8_t,256> indices{};
    std::array<uint16_t,256> palette{};
};
inline IndexedLayerRemap remapIndexedLayer(const std::array<uint16_t,256>& palette,
 unsigned sourceCount, unsigned start, unsigned reserved, bool skipGreen) {
    if (!start || start>255 || reserved>256-start || sourceCount>256)
        throw std::runtime_error("Invalid indexed layer range");
    IndexedLayerRemap out;
    unsigned next=start;
    for(unsigned i=0;i<sourceCount;++i) {
        if(skipGreen && (palette[i]&0x7fff)==0x03e0) continue;
        if(next>=start+reserved) throw std::runtime_error("Indexed layer exceeds reserved range");
        out.indices[i]=static_cast<uint8_t>(next);
        out.palette[next++]=palette[i];
    }
    return out;
}
inline std::vector<uint8_t> applyIndexedRemap(const std::vector<uint8_t>& pixels,
 const IndexedLayerRemap& map, unsigned sourceCount) {
    if(sourceCount>256) throw std::runtime_error("Invalid source count");
    auto out=pixels;
    for(auto& p:out) {
        if(p>=sourceCount) throw std::runtime_error("Pixel outside source palette range");
        p=map.indices[p];
    }
    return out;
}
inline void overlayIndexed(std::vector<uint8_t>& base,const std::vector<uint8_t>& overlay) {
    if(base.size()!=overlay.size()) throw std::runtime_error("Indexed layer size mismatch");
    for(size_t i=0;i<base.size();++i) if(overlay[i]) base[i]=overlay[i];
}
}

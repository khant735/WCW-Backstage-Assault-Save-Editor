#pragma once
#include "pup_core.hpp"
#include "pup_indexed_stage.hpp"
namespace wcw {
struct IndexedPup {
 unsigned width{},height{};
 PupIndexedStage stage;
};
inline IndexedPup decode_indexed_pup(std::span<const std::uint8_t> raw,
 std::span<const std::uint8_t> palette={}){
 auto p=pup_pixels(raw);
 if(palette.empty())palette=p.palette;
 if(palette.size()!=512)throw std::runtime_error("Indexed PUP palette size");
 IndexedPup out;out.width=p.w;out.height=p.h;
 for(unsigned i=0;i<256;++i)
  out.stage.palette[i]=static_cast<std::uint16_t>(tex_le(palette,2*i,2));
 for(unsigned m=0;m<raw[0];++m){
  std::array<std::uint8_t,256> mask{};
  std::copy_n(raw.begin()+16+256*m,256,mask.begin());
  out.stage.masks.push_back(mask);
 }
 out.stage.pixels.assign(p.indices.begin(),p.indices.end());
 for(auto i:out.stage.pixels)++out.stage.histogram[i];
 return out;
}
inline IndexedPup remap_indexed_pup(IndexedPup p,unsigned start,unsigned last){
 p.stage=remap_pup_stage(std::move(p.stage),start,last);
 return p;
}
}

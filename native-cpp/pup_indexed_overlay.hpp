#pragma once
#include "pup_indexed_decode.hpp"
namespace wcw {
enum class IndexedOverlay { Nonzero, Masked, MirroredMasked, MirroredNonzero };
// Both layers must already use the same destination palette namespace.
inline void overlay_indexed_pup(IndexedPup& dst,const IndexedPup& src,IndexedOverlay mode){
 if(dst.width!=src.width||dst.height!=src.height||
 dst.stage.pixels.size()!=src.stage.pixels.size()||
 std::uint64_t(dst.width)*dst.height!=dst.stage.pixels.size())
 throw std::runtime_error("Indexed overlay dimensions");
 if(&dst==&src)throw std::runtime_error("Aliased indexed overlay");
 for(unsigned y=0;y<dst.height;++y)for(unsigned x=0;x<dst.width;++x){
  auto d=std::size_t(y)*dst.width+x;
  auto s=std::size_t(y)*src.width+((mode==IndexedOverlay::MirroredMasked||mode==IndexedOverlay::MirroredNonzero)?src.width-1-x:x);
  auto v=src.stage.pixels[s];
  if(v&&(mode==IndexedOverlay::Nonzero||mode==IndexedOverlay::MirroredNonzero||dst.stage.pixels[d]))dst.stage.pixels[d]=v;
 }
 dst.stage.histogram.fill(0);
 for(auto i:dst.stage.pixels)++dst.stage.histogram[i];
}
inline void copy_indexed_palette(std::array<std::uint16_t,256>& dst,
 const std::array<std::uint16_t,256>& src,unsigned d,unsigned s,unsigned count,
 const std::array<std::uint8_t,256>& mask){
 if(d>256||s>256||count>256-d||count>256-s)throw std::runtime_error("Palette copy range");
 for(unsigned i=0;i<count;++i)if(mask[d+i])dst[d+i]=src[s+i];
}
}

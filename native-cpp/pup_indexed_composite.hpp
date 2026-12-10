#pragma once
#include "pup_indexed_overlay.hpp"
#include <utility>
namespace wcw {
// Diagnostic compositor: caller supplies verified palette ranges and overlay modes.
// Reject conflicting live colours rather than silently corrupting earlier layers.
inline void composite_indexed_region(IndexedPup& dst, IndexedPup src,
 unsigned start,unsigned last,IndexedOverlay mode){
 src=remap_indexed_pup(std::move(src),start,last);
 auto next=dst;
 overlay_indexed_pup(next,src,mode);
 std::array<bool,256> retained{},written{};
 for(unsigned y=0;y<dst.height;++y)for(unsigned x=0;x<dst.width;++x){
  auto d=std::size_t(y)*dst.width+x;
  auto s=std::size_t(y)*src.width+((mode==IndexedOverlay::MirroredMasked||mode==IndexedOverlay::MirroredNonzero)?src.width-1-x:x);
  auto v=src.stage.pixels[s];
  if(v&&(mode==IndexedOverlay::Nonzero||mode==IndexedOverlay::MirroredNonzero||dst.stage.pixels[d]))written[v]=true;
  else retained[dst.stage.pixels[d]]=true;
 }
 for(unsigned i=1;i<256;++i)if(written[i]){
  if(retained[i]&&dst.stage.palette[i]!=src.stage.palette[i])
   throw std::runtime_error("Indexed region palette collision");
  next.stage.palette[i]=src.stage.palette[i];
 }
 // Masks belong to individual source layers, not the combined image.
 next.stage.masks.clear();
 dst=std::move(next);
}
inline Image render_indexed_region(const IndexedPup& p){
 if(std::uint64_t(p.width)*p.height!=p.stage.pixels.size())
  throw std::runtime_error("Indexed region dimensions");
 Image out{p.width,p.height,{}};
 out.pixels.reserve(p.stage.pixels.size());
 for(auto i:p.stage.pixels){auto c=psx_color(p.stage.palette[i]);c[3]=i?255:0;out.pixels.push_back(c);}
 return out;
}
}

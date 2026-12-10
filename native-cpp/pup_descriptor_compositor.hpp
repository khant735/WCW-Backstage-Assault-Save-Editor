#pragma once
#include "pup_indexed_descriptors.hpp"
#include "pup_indexed_composite.hpp"
#include <optional>
namespace wcw {
// Resolver supplies the selected, recoloured source for each descriptor.
// Special operations must be handled explicitly; never silently skip them.
template<class Resolve,class Special>
IndexedPup compose_descriptor_region(unsigned region,unsigned width,unsigned height,
 std::span<const IndexedDescriptor> descriptors,Resolve resolve,Special special){
 if(region>=12||!width||!height||width>256||height>256)
  throw std::runtime_error("Descriptor region dimensions");
 IndexedPup dst;dst.width=width;dst.height=height;
 dst.stage.pixels.resize(std::size_t(width)*height);
 dst.stage.histogram[0]=dst.stage.pixels.size();
 dst.stage.palette[0]=0x83e0;
 for(std::size_t i=0;i<descriptors.size();++i){
  const auto& d=descriptors[i];
  auto src=resolve(region,i,d);
  unsigned mode=d.flags&127;
  if(d.family.empty()&&d.flags==0)continue;
  if(mode>1 || d.family.empty()){
   if(!special(region,i,d,dst,src))
    throw std::runtime_error("Unhandled descriptor operation: "+std::to_string(region)+":"+std::to_string(i));
   continue;
  }
  if(!src)continue;
  auto overlay=mode==1?(d.flags&128?IndexedOverlay::MirroredMasked:IndexedOverlay::Masked):(d.flags&128?IndexedOverlay::MirroredNonzero:IndexedOverlay::Nonzero);
  composite_indexed_region(dst,std::move(*src),d.start,d.last,overlay);
 }
 return dst;
}
}

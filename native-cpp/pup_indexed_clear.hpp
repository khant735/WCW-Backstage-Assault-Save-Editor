#pragma once
#include "pup_indexed_decode.hpp"
#include <algorithm>
namespace wcw {
// FLUFF 800E9A30 -> 800EB660: clear rows [selection,min(height,128)).
// Original image dimensions are signed halfwords; supported PUP heights <=255.
inline void clear_indexed_lower_rows(IndexedPup& p,unsigned selection){
 if(!p.width||!p.height||p.height>255||selection>255||
    std::uint64_t(p.width)*p.height!=p.stage.pixels.size())
  throw std::runtime_error("Invalid indexed clear dimensions");
 unsigned end=std::min(p.height,128u);
 if(selection>=end)return;
 std::fill(p.stage.pixels.begin()+std::size_t(selection)*p.width,
           p.stage.pixels.begin()+std::size_t(end)*p.width,0);
 p.stage.histogram.fill(0);
 for(auto i:p.stage.pixels)++p.stage.histogram[i];
}
// FLUFF 800EB624 -> 800EB584: mask starts at its first pixel,
// destination starts at the selected boundary minus 20.
inline void clear_indexed_sleeve(IndexedPup& dst,const IndexedPup& mask,unsigned boundary){
 if(!dst.width||!dst.height||dst.height>255||boundary<20||boundary>255||
    std::uint64_t(dst.width)*dst.height!=dst.stage.pixels.size()||
    mask.width!=dst.width||
    std::uint64_t(mask.width)*mask.height!=mask.stage.pixels.size()||
    &dst==&mask)
  throw std::runtime_error("Invalid sleeve mask dimensions");
 unsigned start=boundary-20;
 if(start>=dst.height)return;
 auto offset=std::size_t(start)*dst.width;
 auto count=dst.stage.pixels.size()-offset;
 if(mask.stage.pixels.size()<count)
  throw std::runtime_error("Truncated sleeve mask");
 for(std::size_t i=0;i<count;++i)
  if(mask.stage.pixels[i])dst.stage.pixels[offset+i]=0;
 dst.stage.histogram.fill(0);
 for(auto i:dst.stage.pixels)++dst.stage.histogram[i];
}
}

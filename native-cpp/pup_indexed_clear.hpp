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
}

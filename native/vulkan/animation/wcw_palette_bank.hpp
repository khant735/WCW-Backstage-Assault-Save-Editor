#pragma once
#include "wcw_pup_texture.hpp"
namespace wcw {
// PC-side representation; original RAM stores these arrays separately.
struct CostumePaletteBank {
 PupPalette paletteA{},paletteB{};
 std::array<std::array<uint8_t,256>,3> auxiliary{};
};
inline void checkPaletteRange(unsigned offset,unsigned count){
 if(offset>256 || count>256-offset)throw std::out_of_range("Palette range");
}
// Forward copy, including overlapping source/destination arrays.
template<class T>
inline void copyPaletteRange(std::array<T,256>& dst,unsigned d,
 const std::array<T,256>& src,unsigned s,unsigned count,
 const std::array<uint8_t,256>* mask=nullptr,bool nonzero=false){
 checkPaletteRange(d,count);checkPaletteRange(s,count);
 for(unsigned i=0;i<count;++i)
  if((!mask||(*mask)[d+i])&&(!nonzero||src[s+i]))dst[d+i]=src[s+i];
}
inline void mergePaletteBank(CostumePaletteBank& dst,const CostumePaletteBank& src,
 unsigned offset,unsigned count,bool preserveZeroAuxiliary){
 checkPaletteRange(offset,count);
 copyPaletteRange(dst.paletteA,offset,src.paletteA,offset,count);
 copyPaletteRange(dst.paletteB,offset,src.paletteB,offset,count);
 for(unsigned k=0;k<3;++k)
  copyPaletteRange(dst.auxiliary[k],offset,src.auxiliary[k],offset,count,nullptr,preserveZeroAuxiliary);
}
}

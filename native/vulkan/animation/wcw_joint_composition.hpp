#pragma once
#include "wcw_original_hierarchy.hpp"
#include "wcw_q12_rotation.hpp"
#include <stdexcept>
namespace wcw {
using Position = std::array<int32_t,3>;
using JointPositions = std::array<Position,27>;
using JointRotations = std::array<Rotation,27>;
// Original SLUS_012.74 table at file offset 0x7937C, mapped via hierarchy order at RAM 0x80088B44.
// Parent-relative Q12 floor composition matches 156/156 captured translation components.
inline constexpr JointPositions originalOffsets = {{
{56,0,0},{0,0,0},{13,0,0},{-144,0,0},{41,-4,-12},{55,0,1},{40,0,1},{43,-50,-39},{-140,0,0},{70,0,0},{34,0,1},{-44,0,0},{52,0,0},{51,0,0},{50,0,0},{144,0,0},{41,-4,12},{-55,0,-1},{-40,0,-1},{43,-50,39},{140,0,0},{-70,0,0},{-34,0,-1},{44,0,0},{-52,0,0},{56,0,0},{0,0,0}
}};
// Compatibility alias for existing callers.
inline constexpr auto candidateOffsets = originalOffsets;
inline int32_t floorQ12(int64_t v) { return int32_t(v>=0?v/4096:-((-v+4095)/4096)); }
inline JointPositions composePositions(const JointRotations& world, Position root,
 const JointPositions& offsets=originalOffsets) {
 JointPositions out{};
 for(auto index:traversal) {
  const auto& h=hierarchy[index]; auto g=h.group;
  if(h.parent<0) {out[g]=root; continue;}
  auto p=hierarchy[h.parent].group;
  for(int i=0;i<3;++i) {
   int64_t sum=0;
   for(int j=0;j<3;++j) sum+=int64_t(world[p][i][j])*offsets[g][j];
   out[g][i]=out[p][i]+floorQ12(sum);
  }
 }
 return out;
}
}

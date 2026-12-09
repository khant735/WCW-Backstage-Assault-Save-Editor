#pragma once
#include "wcw_cat_transform.hpp"
#include "../mesh_data.hpp"
namespace wcw {
// One explicit original group and joint-local position per mesh corner.
// Keep this mapping in original corner order; do not deduplicate across groups.
struct BoundCorner {
 uint8_t group;
 Position local;
};
inline MeshData poseMesh(const MeshData& source,
 const std::vector<BoundCorner>& binding,
 const SkeletonTransforms& pose) {
 if(binding.size()!=source.vertices.size())
  throw std::invalid_argument("skeletal binding corner count mismatch");
 for(auto index:source.indices)
  if(index>=source.vertices.size())
   throw std::invalid_argument("skeletal mesh index outside mesh");
 MeshData result=source;
 for(size_t i=0;i<binding.size();++i){
  const auto& b=binding[i];
  if(b.group>=pose.size())
   throw std::invalid_argument("skeletal group outside original hierarchy");
  auto p=transformVertex(pose[b.group],b.local);
  for(unsigned axis=0;axis<3;++axis)
   result.vertices[i].position[axis]=static_cast<float>(p[axis]);
 }
 return result;
}
}

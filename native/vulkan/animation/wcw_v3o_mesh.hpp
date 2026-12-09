#pragma once
#include "wcw_v3o.hpp"
#include "wcw_mesh_pose.hpp"
namespace wcw {
struct V3OBoundMesh {
 MeshData mesh;
 std::vector<BoundCorner> binding;
};
// Material resolver must supply atlas UVs/rect/address mode for the original
// page and CLUT. No assumed page-to-atlas mapping or inverse bind rounding.
template<class ResolveMaterial>
inline V3OBoundMesh buildV3OMesh(const V3OModel& model,const SkeletonTransforms& pose,ResolveMaterial resolve){
 V3OBoundMesh out;
 for(const auto& packet:model.polygons){
  if(packet.count!=3&&packet.count!=4)throw std::invalid_argument("V3O polygon count");
  std::array<MeshVertex,4> corners{};
  for(unsigned j=0;j<packet.count;++j){
   if(packet.indices[j]>=model.vertices.size())throw std::invalid_argument("V3O vertex index");
   const auto& v=model.vertices[packet.indices[j]];
   if(v.group>=26)throw std::invalid_argument("V3O geometry group");
   Position local{v.local[0],v.local[1],v.local[2]};
   auto& c=corners[j];
   resolve(c,packet.tpage,packet.clut,packet.uv[j][0],packet.uv[j][1]);
   c.tpage=packet.tpage;c.clut=packet.clut;
   for(unsigned k=0;k<3;++k)c.rgba[k]=packet.rgb[j][k];
   c.rgba[3]=255;
   auto p=transformVertex(pose[v.group],local);
   for(unsigned k=0;k<3;++k)c.position[k]=static_cast<float>(p[k]);
   out.binding.push_back({v.group,local});
  }
  out.mesh.append(corners,packet.count);
 }
 return out;
}
}

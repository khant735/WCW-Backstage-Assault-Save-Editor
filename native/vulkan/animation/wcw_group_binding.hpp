#pragma once
#include "wcw_mesh_pose.hpp"
#include <fstream>
#include <cstring>
#include <limits>
namespace wcw {
inline std::vector<uint8_t> loadCornerGroups(const std::string& path,size_t expected){
 std::ifstream f(path,std::ios::binary);
 char header[8]{};
 if(!f.read(header,8)||std::memcmp(header,"WCG1",4))
  throw std::runtime_error("Invalid WCG1 header");
 uint32_t count=0;
 for(unsigned i=0;i<4;++i)count|=uint32_t(uint8_t(header[4+i]))<<(8*i);
 if(count!=expected)throw std::runtime_error("WCG1 corner count mismatch");
 std::vector<uint8_t> groups(count);
 if(count&&!f.read(reinterpret_cast<char*>(groups.data()),count))
  throw std::runtime_error("Truncated WCG1 groups");
 if(f.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Trailing WCG1 bytes");
 for(auto g:groups)if(g>=27)throw std::runtime_error("Invalid WCG1 group");
 return groups;
}
// Input positions must be in original game units and in the supplied bind pose.
// Transpose approximates inverse for quantized orthonormal Q12 rotations.
inline std::vector<BoundCorner> bindWorldCorners(const MeshData& mesh,
 const std::vector<uint8_t>& groups,const SkeletonTransforms& bind){
 if(groups.size()!=mesh.vertices.size())throw std::invalid_argument("Group count mismatch");
 std::vector<BoundCorner> result;
 result.reserve(groups.size());
 for(size_t i=0;i<groups.size();++i){
  auto g=groups[i];
  if(g>=bind.size())throw std::invalid_argument("Invalid group");
  const auto& j=bind[g];
  BoundCorner b{g,{}};
  for(unsigned a=0;a<3;++a){
   double sum=0;
   for(unsigned k=0;k<3;++k)
    sum+=double(j.rotation[k][a])*(double(mesh.vertices[i].position[k])-j.translation[k]);
   double v=std::round(sum/4096.0);
   if(!std::isfinite(v)||v<std::numeric_limits<int32_t>::min()||v>std::numeric_limits<int32_t>::max())
    throw std::runtime_error("Bind coordinate outside integer range");
   b.local[a]=static_cast<int32_t>(v);
  }
  result.push_back(b);
 }
 return result;
}
}

#pragma once
#include <cstdint>
#include <vector>
#include <array>
#include <stdexcept>
#include <limits>
#include <cmath>
#include <unordered_map>
#include <string>
namespace wcw {
struct MeshVertex {
 float position[3];
 float uv[2];
 uint8_t rgba[4];
 uint16_t tpage,clut;
 float atlasRect[4]{}; // normalized origin and extent
 uint32_t addressMode=0; // 0 legacy, 1 clamp, 2 repeat
};
struct MeshData {
 std::vector<MeshVertex> vertices;
 std::vector<uint32_t> indices;
 // Exact attribute matching; preserve primitive order and all texture seams.
 // Only use on non-picking meshes: legacy picking derives IDs from vertex indices.
 void deduplicate(){
  std::unordered_map<std::string,uint32_t> seen;
  std::vector<MeshVertex> unique;
  std::vector<uint32_t> remap(vertices.size());
  unique.reserve(vertices.size());seen.reserve(vertices.size());
  for(size_t i=0;i<vertices.size();++i){
   const auto& v=vertices[i];
   std::string key;
   auto add=[&](const void* p,size_t n){key.append(static_cast<const char*>(p),n);};
   add(v.position,sizeof(v.position));add(v.uv,sizeof(v.uv));add(v.rgba,sizeof(v.rgba));
   add(&v.tpage,sizeof(v.tpage));add(&v.clut,sizeof(v.clut));
   add(v.atlasRect,sizeof(v.atlasRect));add(&v.addressMode,sizeof(v.addressMode));
   auto result=seen.emplace(std::move(key),static_cast<uint32_t>(unique.size()));
   if(result.second)unique.push_back(v);
   remap[i]=result.first->second;
  }
  for(auto i:indices)if(i>=remap.size())throw std::invalid_argument("index outside mesh");
  for(auto& i:indices)i=remap[i];
  vertices.swap(unique);
 }
 // PSX packet corner order: quad triangles 0,1,2 and 2,1,3.
 // Preserve separate corners to avoid merging UV seams or palette references.
 void append(const std::array<MeshVertex,4>& corners,uint32_t count){
  if(count!=3&&count!=4)throw std::invalid_argument("polygon corner count");
  if(vertices.size()>std::numeric_limits<uint32_t>::max()-count)throw std::overflow_error("mesh index range");
  for(uint32_t i=0;i<count;++i){
   for(float x:corners[i].position)if(!std::isfinite(x))throw std::invalid_argument("position");
   for(float x:corners[i].uv)if(!std::isfinite(x))throw std::invalid_argument("uv");
  }
  vertices.reserve(vertices.size()+count);
  indices.reserve(indices.size()+(count==4?6:3));
  auto base=static_cast<uint32_t>(vertices.size());
  vertices.insert(vertices.end(),corners.begin(),corners.begin()+count);
  indices.insert(indices.end(),{base,base+1,base+2});
  if(count==4)indices.insert(indices.end(),{base+2,base+1,base+3});
 }
};
}

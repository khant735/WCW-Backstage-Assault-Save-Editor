#pragma once
#include <cstdint>
#include <vector>
#include <array>
#include <stdexcept>
#include <limits>
#include <cmath>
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

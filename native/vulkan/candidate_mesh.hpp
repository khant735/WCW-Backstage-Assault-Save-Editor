#pragma once
#include "mesh_data.hpp"
#include <fstream>
#include <cstring>
#include <string>
namespace wcw {
inline MeshData loadCandidateMesh(const std::string& path,bool* lineList=nullptr,std::vector<uint8_t>* groups=nullptr){
 std::ifstream f(path,std::ios::binary);
 auto read=[&](void* p,size_t n){if(!f.read(static_cast<char*>(p),n))throw std::runtime_error("Truncated candidate mesh");};
 char magic[4];read(magic,4);bool lines=!std::memcmp(magic,"WCL2",4);if(lines&&!lineList)throw std::runtime_error("Line mesh requires line pipeline");if(lineList)*lineList=lines;bool bound=!std::memcmp(magic,"WCGM",4);std::vector<uint8_t> embedded;bool extended=lines||!std::memcmp(magic,"WCM2",4);if(!bound&&!extended&&std::memcmp(magic,"WCM1",4))throw std::runtime_error("Candidate mesh magic");
 uint32_t count;read(&count,4);if(!count||count>1000000)throw std::runtime_error("Candidate polygon count");
 MeshData m;
 for(uint32_t i=0;i<count;++i){
  uint32_t n;read(&n,4);if(lines?n!=2:(n!=3&&n!=4))throw std::runtime_error("Candidate polygon size");
  std::array<MeshVertex,4> p{};
  for(uint32_t j=0;j<n;++j){
   auto& v=p[j];read(v.position,12);read(v.uv,8);read(v.rgba,4);read(&v.tpage,2);read(&v.clut,2);
   if(bound){uint8_t g;read(&g,1);if(g>=27)throw std::runtime_error("Invalid embedded skeletal group");embedded.push_back(g);}
   if(extended){read(v.atlasRect,16);read(&v.addressMode,4);if(v.addressMode<1||v.addressMode>2)throw std::runtime_error("Address mode");for(float q:v.atlasRect)if(!std::isfinite(q)||q<0||q>1)throw std::runtime_error("Atlas rectangle");if(v.atlasRect[2]<=0||v.atlasRect[3]<=0||v.atlasRect[0]+v.atlasRect[2]>1||v.atlasRect[1]+v.atlasRect[3]>1)throw std::runtime_error("Atlas extent");}
   if(!extended&&(v.uv[0]<0||v.uv[0]>1||v.uv[1]<0||v.uv[1]>1))throw std::runtime_error("Candidate atlas UV");
  }
  if(lines){
   for(uint32_t j=0;j<2;++j){
    for(float x:p[j].position)if(!std::isfinite(x))throw std::runtime_error("Line position");
    for(float x:p[j].uv)if(!std::isfinite(x))throw std::runtime_error("Line UV");
    m.indices.push_back(static_cast<uint32_t>(m.vertices.size()));
    m.vertices.push_back(p[j]);
   }
  }else m.append(p,n);
 }
 if(f.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Trailing candidate mesh bytes");
 if(groups)*groups=std::move(embedded);
 return m;
}
}

#pragma once
#include "mesh_data.hpp"
#include <fstream>
#include <cstring>
#include <string>
namespace wcw {
inline MeshData loadCandidateMesh(const std::string& path){
 std::ifstream f(path,std::ios::binary);
 auto read=[&](void* p,size_t n){if(!f.read(static_cast<char*>(p),n))throw std::runtime_error("Truncated candidate mesh");};
 char magic[4];read(magic,4);if(std::memcmp(magic,"WCM1",4))throw std::runtime_error("Candidate mesh magic");
 uint32_t count;read(&count,4);if(!count||count>1000000)throw std::runtime_error("Candidate polygon count");
 MeshData m;
 for(uint32_t i=0;i<count;++i){
  uint32_t n;read(&n,4);if(n!=3&&n!=4)throw std::runtime_error("Candidate polygon size");
  std::array<MeshVertex,4> p{};
  for(uint32_t j=0;j<n;++j){
   auto& v=p[j];read(v.position,12);read(v.uv,8);read(v.rgba,4);read(&v.tpage,2);read(&v.clut,2);
   if(v.uv[0]<0||v.uv[0]>1||v.uv[1]<0||v.uv[1]>1)throw std::runtime_error("Candidate atlas UV");
  }
  m.append(p,n);
 }
 if(f.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Trailing candidate mesh bytes");
 return m;
}
}

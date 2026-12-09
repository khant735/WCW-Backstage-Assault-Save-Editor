#pragma once
#include "wcw_q12_rotation.hpp"
#include <fstream>
#include <string>
namespace wcw {
inline TrigTable loadOriginalTrig(const std::string& path){
 std::ifstream in(path,std::ios::binary);
 char magic[8]{};
 if(!in.read(magic,8)||std::string(magic,8)!="PS-X EXE")
  throw std::runtime_error("Expected original PS-X EXE");
 in.seekg(0x7B7A0);
 TrigTable t{};
 for(auto& pair:t)for(auto& v:pair){
  unsigned char b[2]{};
  if(!in.read(reinterpret_cast<char*>(b),2))
   throw std::runtime_error("Truncated original trig table");
  int n=int(b[0])+256*int(b[1]);
  v=static_cast<int16_t>(n>=32768?n-65536:n);
  if(v<-4096||v>4096)throw std::runtime_error("Invalid original trig value");
 }
 if(t[0]!=std::array<int16_t,2>{0,4096}||
    t[1024]!=std::array<int16_t,2>{4096,0}||
    t[2048]!=std::array<int16_t,2>{0,-4096}||
    t[3072]!=std::array<int16_t,2>{-4096,0})
  throw std::runtime_error("Unsupported executable trig layout");
 return t;
}
}

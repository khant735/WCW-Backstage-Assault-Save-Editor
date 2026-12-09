#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <stdexcept>
namespace wcw {
struct CawMenuEntry { std::string category,name; unsigned ordinal; };
inline std::vector<CawMenuEntry> decodeCawMenuNames(const std::vector<uint8_t>& b) {
 constexpr size_t begin=0x51984,end=0x528b8;
 constexpr uint32_t base=0x800b1b20;
 if(b.size()<end) throw std::runtime_error("Truncated CAW table");
 std::vector<CawMenuEntry> out;
 std::string category; unsigned ordinal=0;
 for(size_t p=begin;p<end;p+=4) {
  uint32_t ptr=uint32_t(b[p])|(uint32_t(b[p+1])<<8)|(uint32_t(b[p+2])<<16)|(uint32_t(b[p+3])<<24);
  if(!ptr){category.clear();continue;}
  if(ptr<base || ptr-base>=b.size()) throw std::runtime_error("Invalid CAW pointer");
  std::string s; size_t j=ptr-base;
  while(j<b.size() && b[j]) {if(b[j]>127 || s.size()>=512) throw std::runtime_error("Invalid CAW string"); s+=char(b[j++]);}
  if(j==b.size() || s.empty()) throw std::runtime_error("Invalid CAW name");
  if(category.empty()){category=s;ordinal=0;}else out.push_back({category,s,ordinal++});
 }
 return out;
}
}

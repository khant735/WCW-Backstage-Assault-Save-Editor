#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <stdexcept>
namespace wcw {
using CostumeNames=std::array<std::array<std::string,4>,64>;
inline CostumeNames decodeCostumeNames(const std::vector<uint8_t>& overlay) {
 constexpr size_t table=0x528f0;
 constexpr uint32_t base=0x800b1b20;
 if(overlay.size()<table+1024) throw std::runtime_error("Truncated costume name table");
 CostumeNames names{};
 for(size_t i=0;i<256;++i) {
  size_t p=table+i*4;
  uint32_t ptr=uint32_t(overlay[p])|(uint32_t(overlay[p+1])<<8)|(uint32_t(overlay[p+2])<<16)|(uint32_t(overlay[p+3])<<24);
  if(ptr<base || ptr-base>=overlay.size()) throw std::runtime_error("Invalid costume name pointer");
  auto& name=names[i/4][i%4];
  for(size_t j=ptr-base;j<overlay.size() && name.size()<128;++j) {
   auto c=overlay[j];
   if(!c) { if(name.empty()) throw std::runtime_error("Empty costume name"); break; }
   if(c!=10 && (c<32 || c>126)) throw std::runtime_error("Invalid costume name character");
   name+=c==10?' ':char(c);
   if(j+1==overlay.size() || name.size()==128) throw std::runtime_error("Unterminated costume name");
  }
 }
 if(names[19][0]!="YELLOW TRUNKS" || names[19][3]!="nWo JARRETT") throw std::runtime_error("Unsupported costume name table");
 return names;
}
}

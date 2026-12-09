#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
#include <stdexcept>
#include <map>
#include <algorithm>
namespace wcw {
struct AssetSpan { size_t offset, size; };
inline uint32_t bigBE(const std::vector<uint8_t>& b,size_t p) {
 if(p>b.size() || b.size()-p<4) throw std::runtime_error("Truncated BIGF word");
 return uint32_t(b[p])<<24 | uint32_t(b[p+1])<<16 | uint32_t(b[p+2])<<8 | b[p+3];
}
inline std::string assetKey(std::string s) { for(auto& c:s) if(c>='A'&&c<='Z') c+=32; return s; }
using AssetIndex=std::multimap<std::string,AssetSpan>;
inline void indexBig(const std::vector<uint8_t>& b,size_t base,size_t size,const std::string& prefix,AssetIndex& out,unsigned depth=0) {
 if(depth>16 || base>b.size() || size>b.size()-base || size<16 || bigBE(b,base)!=0x42494746) throw std::runtime_error("Invalid BIGF");
 size_t end=bigBE(b,base+12), count=bigBE(b,base+8), p=16;
 if(end<16 || end>size || count>(end-16)/9) throw std::runtime_error("Invalid BIGF directory");
 for(size_t i=0;i<count;++i) {
  if(p>end || end-p<9) throw std::runtime_error("Truncated BIGF entry");
  size_t off=bigBE(b,base+p), n=bigBE(b,base+p+4); p+=8;
  std::string name; while(p<end && b[base+p]) name+=char(b[base+p++]);
  if(p==end || name.empty() || name.find_first_of("/\\")!=std::string::npos || off<end || off>size || n>size-off) throw std::runtime_error("Invalid BIGF entry");
  ++p; auto key=prefix+assetKey(name);
  if(n>=4 && bigBE(b,base+off)==0x42494746) indexBig(b,base+off,n,key+"/",out,depth+1);
  else out.emplace(key,AssetSpan{base+off,n});
 }
}
inline AssetIndex indexBig(const std::vector<uint8_t>& b) { AssetIndex out; indexBig(b,0,b.size(),"",out); return out; }
// Exact path lookup only; never silently substitute a different costume part.
inline const AssetSpan* findAsset(const AssetIndex& index,const std::string& path) {
 auto range=index.equal_range(assetKey(path)); if(range.first==range.second) return nullptr; auto next=range.first; if(++next!=range.second) throw std::runtime_error("Ambiguous BIGF path: "+path); return &range.first->second;
}
 // Resolve duplicates only when their stored payloads are exactly equal.
inline const AssetSpan* findIdenticalAsset(const std::vector<uint8_t>& bytes,const AssetIndex& index,const std::string& path) {
 auto range=index.equal_range(assetKey(path));
 if(range.first==range.second) return nullptr;
 const auto& first=range.first->second;
 auto valid=[&](const AssetSpan& s){return s.offset<=bytes.size() && s.size<=bytes.size()-s.offset;};
 if(!valid(first)) throw std::runtime_error("Invalid asset span");
 for(auto it=range.first;it!=range.second;++it) {
  const auto& s=it->second;
  if(!valid(s) || s.size!=first.size || !std::equal(bytes.begin()+first.offset,bytes.begin()+first.offset+first.size,bytes.begin()+s.offset))
   throw std::runtime_error("Conflicting BIGF payloads: "+path);
 }
 return &first;
}
}

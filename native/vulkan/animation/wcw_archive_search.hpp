#pragma once
#include "wcw_asset_index.hpp"
#include <array>
namespace wcw {
struct CostumeArchiveSource {
 const std::vector<uint8_t>* bytes=nullptr;
 const AssetIndex* index=nullptr;
 std::string directory;
};
struct CostumeAssetMatch {
 const std::vector<uint8_t>* bytes=nullptr;
 AssetSpan span{};
 unsigned source=3;
 explicit operator bool() const { return bytes!=nullptr; }
};
// Ordinary archive lookup path in FLUFF 0x800E9CC0..0x800E9DC8.
// Caller handles the earlier preparation bypass and filename generation.
inline CostumeAssetMatch searchCostumeAsset(
 const std::array<CostumeArchiveSource,3>& sources,const std::string& filename) {
 if(filename.empty()) return {};
 for(unsigned i=0;i<sources.size();++i) {
  const auto& s=sources[i];
  if(!s.bytes && !s.index) continue;
  if(!s.bytes || !s.index) throw std::runtime_error("Incomplete costume archive source");
  auto path=s.directory;
  if(!path.empty() && path.back()!='/') path+='/';
  if(auto span=findIdenticalAsset(*s.bytes,*s.index,path+filename))
   return {s.bytes,*span,i};
 }
 return {};
}
}

#pragma once
#include "wcw_asset_index.hpp"
#include "wcw_region_descriptors.hpp"
namespace wcw {
struct DescriptorAsset {
 size_t region, layer;
 OriginalLayerDescriptor descriptor;
 std::string filename;
 const AssetSpan* span;
};
inline std::string descriptorFilename(const OriginalLayerDescriptor& d) {
 auto p=d.prefix();
 if(p.empty() || !d.selection()) return {};
 constexpr char hex[]="0123456789abcdef";
 p+=hex[d.selection()>>4]; p+=hex[d.selection()&15];
 return assetKey(p+".pup");
}
// Candidate lookup in one archive. Preserve unresolved and procedural layers.
// Skin variants and special aliases require separate selection policies.
inline std::vector<DescriptorAsset> resolveDescriptorAssets(
 const OriginalRegionDescriptors& regions,const std::vector<uint8_t>& bytes,
 const AssetIndex& index,const std::string& directory="") {
 std::vector<DescriptorAsset> out;
 for(size_t r=0;r<regions.size();++r)
  for(size_t l=0;l<regions[r].size();++l) {
   const auto& d=regions[r][l]; auto name=descriptorFilename(d);
   const AssetSpan* span=name.empty()?nullptr:findIdenticalAsset(bytes,index,directory+name);
   out.push_back({r,l,d,name,span});
  }
 return out;
}
}

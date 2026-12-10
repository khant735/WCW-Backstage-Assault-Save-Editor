#pragma once
#include "pup_indexed_composite.hpp"
#include "pup_upload_layout.hpp"
#include "pup_capture_validation.hpp"
namespace wcw {
struct AtlasUploadComparison {
 PupUploadTransfer transfer;
 CaptureComparison bytes;
};
inline std::vector<AtlasUploadComparison> validate_indexed_region_upload(
 unsigned id,const IndexedPup& candidate,const CawCaptureReference& reference,
 std::span<const std::uint8_t> vram){
 if(id>=reference.regions.size())throw std::runtime_error("Region index");
 const auto& r=reference.regions[id];
 if(candidate.width!=r.width||candidate.height!=r.height||
    candidate.stage.pixels.size()!=std::size_t(r.width)*r.height)
  throw std::runtime_error("Candidate region dimensions differ from capture");
 std::span<const std::uint8_t> pixels(candidate.stage.pixels);
 std::vector<AtlasUploadComparison> results;
 for(auto t:pup_upload_transfers(id,{r.x,r.y,r.width,r.height})){
  auto count=std::size_t(t.wordWidth)*t.height*2;
  if(t.byteOffset>pixels.size()||count>pixels.size()-t.byteOffset)
   throw std::runtime_error("Candidate upload bounds");
  results.push_back({t,compare_vram_upload(pixels.subspan(t.byteOffset,count),
    vram,t.x,t.y,t.wordWidth,t.height)});
 }
 return results;
}
inline CaptureComparison validate_indexed_palette(const IndexedPup& candidate,
 std::span<const std::uint8_t> vram,unsigned palette){
 if(vram.size()!=1048576||palette>=2)throw std::runtime_error("Palette capture bounds");
 std::array<std::uint8_t,512> bytes{};
 for(unsigned i=0;i<256;++i){auto c=candidate.stage.palette[i];bytes[2*i]=c&255;bytes[2*i+1]=c>>8;}
 return compare_capture_bytes(bytes,vram.subspan((256+palette)*2048+1024,512));
}
}

#pragma once
#include "pup_texture_pages.hpp"
#include "pup_capture_validation.hpp"
namespace wcw {
// Reference path only: captured artwork, not reconstructed costume assets.
inline PupTexturePages captured_texture_pages(std::span<const std::uint8_t> vram){
 if(vram.size()!=1024*512*2)throw std::runtime_error("Expected raw PS1 VRAM");
 PupTexturePages pages;
 pages.upload(0,0,1024,512,vram);
 return pages;
}
inline PupTexturePages captured_caw_texture_pages(std::span<const std::uint8_t> ram,std::span<const std::uint8_t> vram){
 auto reference=validate_caw_capture(ram,vram);
 for(unsigned i=0;i<12;++i){
  auto a=reference.regions[i];auto b=captured_caw_layout[i];
  if(a.x!=b.x||a.y!=b.y||a.width!=b.width||a.height!=b.height)
   throw std::runtime_error("Unexpected CAW texture layout");
 }
 for(auto p:reference.palettes)if(!p.exact())throw std::runtime_error("CAW palette capture mismatch");
 return captured_texture_pages(vram);
}
}

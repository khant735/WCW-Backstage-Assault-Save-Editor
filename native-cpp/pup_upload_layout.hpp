#pragma once
#include <array>
#include <vector>
#include <cstddef>
#include <stdexcept>
namespace wcw {
struct PupUploadRegion {unsigned x,y,width,height;};
inline constexpr std::array<PupUploadRegion,12> captured_caw_layout{{
 {896,272,64,96},{960,272,64,96},{896,320,64,64},
 {928,320,64,64},{992,320,64,64},{992,384,32,128},
 {960,384,32,128},{1008,384,32,128},{976,384,32,128},
 {928,384,64,128},{896,384,64,128},{960,320,64,64}
}};
struct PupUploadTransfer {unsigned x,y,wordWidth,height;std::size_t byteOffset;};
// FLUFF.OVR 800EA904..800EAAAC. Offset relative to image pixels (+16).
// CAW layout verified in four Jarrett RAM captures; not match layout.
inline std::vector<PupUploadTransfer> pup_upload_transfers(unsigned id,PupUploadRegion r){
 if(id>=12||!r.width||!r.height||r.width%2||(id<2&&r.height%2))
  throw std::invalid_argument("PUP upload dimensions");
 unsigned w=r.width/2,h=id<2?r.height/2:r.height;
 std::vector<PupUploadTransfer> out;
 if(id!=1)out.push_back({r.x,r.y,w,h,0});
 if(id<2){
  out.push_back({r.x+w,r.y,w,h,std::size_t(r.width)*r.height/2});
  if(id==0)out.push_back({r.x+2*w,r.y,w,h,std::size_t(r.width)*r.height/2});
 }
 return out;
}
}

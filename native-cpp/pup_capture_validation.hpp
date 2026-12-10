#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <cstddef>
namespace wcw {
struct CaptureComparison { std::size_t total{}, matching{}; bool exact() const {return total==matching;} };
inline CaptureComparison compare_capture_bytes(std::span<const std::uint8_t> a,std::span<const std::uint8_t> b){
 if(a.size()!=b.size()) throw std::runtime_error("Capture comparison size mismatch");
 CaptureComparison r{a.size(),0}; for(std::size_t i=0;i<a.size();++i) r.matching+=a[i]==b[i]; return r;
}
struct CaptureRegion {unsigned x,y,width,height;};
struct CawCaptureReference {
 std::array<CaptureRegion,12> regions{};
 std::array<CaptureComparison,2> palettes{};
};
inline CawCaptureReference validate_caw_capture(std::span<const std::uint8_t> ram,std::span<const std::uint8_t> vram){
 if(ram.size()!=2097152 || vram.size()!=1048576) throw std::runtime_error("Expected raw PS1 RAM and VRAM");
 auto u16=[&](std::size_t p){return unsigned(ram[p])|(unsigned(ram[p+1])<<8);};
 CawCaptureReference r;
 for(unsigned i=0;i<12;++i) r.regions[i]={u16(0x10ff00+4*i),u16(0x10ff02+4*i),u16(0x10fe70+4*i),u16(0x10fe72+4*i)};
 for(unsigned i=0;i<2;++i) r.palettes[i]=compare_capture_bytes(ram.subspan(0x112e58+512*i,512),vram.subspan((256+i)*2048+1024,512));
 return r;
}
// Compare a tightly packed candidate GPU upload with a rectangle in raw VRAM.
// x and width are 16-bit VRAM words, not 8-bit texture pixels.
inline CaptureComparison compare_vram_upload(std::span<const std::uint8_t> candidate,std::span<const std::uint8_t> vram,unsigned x,unsigned y,unsigned width,unsigned height){
 if(vram.size()!=1048576 || !width || !height || x>=1024 || y>=512 || width>1024-x || height>512-y || candidate.size()!=std::size_t(width)*height*2) throw std::runtime_error("Invalid VRAM upload rectangle");
 CaptureComparison out{};
 for(unsigned row=0;row<height;++row){auto r=compare_capture_bytes(candidate.subspan(std::size_t(row)*width*2,width*2),vram.subspan(std::size_t(y+row)*2048+x*2,width*2));out.total+=r.total;out.matching+=r.matching;}
 return out;
}
}

#pragma once
#include "pup_indexed_decode.hpp"
#include "pup_upload_layout.hpp"
namespace wcw {
// Raw PS1 VRAM: 1024 words per row, little endian.
class PupTexturePages {
 std::vector<std::uint8_t> bytes_=std::vector<std::uint8_t>(1024*512*2);
public:
 void upload(unsigned x,unsigned y,unsigned w,unsigned h,std::span<const std::uint8_t> data){
  if(!w||!h||x>=1024||y>=512||w>1024-x||h>512-y||data.size()!=std::size_t(w)*h*2)
   throw std::runtime_error("Texture upload bounds");
  for(unsigned row=0;row<h;++row)
   std::copy_n(data.begin()+std::size_t(row)*w*2,w*2,bytes_.begin()+(std::size_t(y+row)*1024+x)*2);
 }
 void upload_region(unsigned id,PupUploadRegion r,const IndexedPup& p){
  if(p.width!=r.width||p.height!=r.height||p.stage.pixels.size()!=std::size_t(r.width)*r.height)
   throw std::runtime_error("Texture region dimensions");
  auto data=std::span<const std::uint8_t>(p.stage.pixels);
  for(auto t:pup_upload_transfers(id,r)){
   auto n=std::size_t(t.wordWidth)*t.height*2;
   if(t.byteOffset>data.size()||n>data.size()-t.byteOffset)throw std::runtime_error("Texture region source bounds");
   upload(t.x,t.y,t.wordWidth,t.height,data.subspan(t.byteOffset,n));
  }
 }
 void upload_palette(unsigned x,unsigned y,const std::array<std::uint16_t,256>& palette){
  std::array<std::uint8_t,512> raw{};
  for(unsigned i=0;i<256;++i){raw[i*2]=palette[i]&255;raw[i*2+1]=palette[i]>>8;}
  upload(x,y,256,1,raw);
 }
 std::span<const std::uint8_t> bytes()const{return bytes_;}
 Image decode_page(unsigned tpage,unsigned clut)const{
  unsigned depth=(tpage>>7)&3,x=(tpage&15)*64,y=((tpage>>4)&1)*256;
  unsigned cx=(clut&63)*16,cy=(clut>>6)&511;
  if(depth==3)throw std::runtime_error("Unsupported texture depth");
  auto word=[&](unsigned wx,unsigned wy){
   auto pos=(std::size_t(wy&511)*1024+(wx&1023))*2;
   return unsigned(bytes_[pos])|(unsigned(bytes_[pos+1])<<8);
  };
  Image out{256,256,{}};out.pixels.reserve(65536);
  for(unsigned v=0;v<256;++v)for(unsigned u=0;u<256;++u){
   unsigned c;
   if(depth==0){auto i=(word(x+u/4,y+v)>>((u%4)*4))&15;c=word(cx+i,cy);}
   else if(depth==1){auto i=(word(x+u/2,y+v)>>((u%2)*8))&255;c=word(cx+i,cy);}
   else c=word(x+u,y+v);
   auto rgba=psx_color(static_cast<std::uint16_t>(c));
   rgba[3]=c?255:0;out.pixels.push_back(rgba);
  }
  return out;
 }
};
}

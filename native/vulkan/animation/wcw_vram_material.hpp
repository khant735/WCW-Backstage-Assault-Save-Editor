#pragma once
#include "../mesh_data.hpp"
#include <map>
#include <utility>
namespace wcw {
// Diagnostic resolver for a complete little-endian 1024x512 PS1 VRAM dump.
// Each page/palette pair gets a separate 256x256 RGBA tile.
class VramMaterialAtlas {
 std::vector<uint8_t> vram;
 std::map<std::pair<uint16_t,uint16_t>,unsigned> slots;
 unsigned side;
 uint16_t word(unsigned x,unsigned y)const{
  size_t i=2*((y&511)*1024+(x&1023));
  return uint16_t(vram[i]|(uint16_t(vram[i+1])<<8));
 }
public:
 std::vector<uint8_t> rgba;
 explicit VramMaterialAtlas(std::vector<uint8_t> dump,unsigned atlasSide=2048):
 vram(std::move(dump)),side(atlasSide){
  if(vram.size()!=1048576||side<256||side>8192||side%256)
   throw std::invalid_argument("VRAM or atlas dimensions");
  rgba.resize(size_t(side)*side*4);
 }
 unsigned width()const{return side;}
 void operator()(MeshVertex& vertex,uint16_t page,uint16_t clut,uint8_t u,uint8_t v){
  unsigned depth=(page>>7)&3;
  if(depth==3)throw std::invalid_argument("Reserved PS1 texture depth");
  auto key=std::make_pair(page,depth==2?uint16_t(0):clut);
  unsigned tiles=side/256;
  auto it=slots.find(key);
  if(it==slots.end()){
   unsigned slot=static_cast<unsigned>(slots.size());
   if(slot>=tiles*tiles)throw std::runtime_error("VRAM material atlas full");
   unsigned ox=(slot%tiles)*256,oy=(slot/tiles)*256;
   unsigned px=(page&15)*64,py=((page>>4)&1)*256;
   unsigned cx=(clut&63)*16,cy=(clut>>6)&511;
   for(unsigned y=0;y<256;++y)for(unsigned x=0;x<256;++x){
    uint16_t color;
    if(depth==0){unsigned index=(word(px+x/4,py+y)>>(4*(x%4)))&15;color=word(cx+index,cy);}
    else if(depth==1){unsigned index=(word(px+x/2,py+y)>>(8*(x%2)))&255;color=word(cx+index,cy);}
    else color=word(px+x,py+y);
    size_t i=4*(size_t(oy+y)*side+ox+x);
    for(unsigned k=0;k<3;++k){unsigned c=(color>>(5*k))&31;rgba[i+k]=uint8_t((c<<3)|(c>>2));}
    // STP blending is a separate PS1 draw-state concern; preserve opaque nonzero texels.
    rgba[i+3]=color?255:0;
   }
   it=slots.emplace(key,slot).first;
  }
  unsigned ox=(it->second%tiles)*256,oy=(it->second/tiles)*256;
  vertex.uv[0]=(float(ox)+float(u)+0.5f)/side;
  vertex.uv[1]=(float(oy)+float(v)+0.5f)/side;
  vertex.atlasRect[0]=float(ox)/side;vertex.atlasRect[1]=float(oy)/side;
  vertex.atlasRect[2]=vertex.atlasRect[3]=256.0f/side;
  vertex.addressMode=0;
 }
};
}

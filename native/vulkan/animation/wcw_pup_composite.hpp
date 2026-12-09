#pragma once
#include "wcw_pup_texture.hpp"
#include <optional>
namespace wcw {
using PupColour=std::array<uint8_t,4>;
inline int pupBrightness(int c,int s){
 if(s<128)return (c*(s+((s*(128-s))>>8)))>>7;
 if(s==128)return c;
 int d=s-128;s-=(d*(128-d))>>8;
 return std::min(255,(c*(255-s)+(s-128)*255)>>7);
}
inline std::array<uint8_t,256> pupInverseBrightness(){
 std::array<uint8_t,256> out{};
 for(int v=0;v<256;++v){
  if(v==128){out[v]=128;continue;}
  int lo=v<128?0:128,hi=v<128?128:256,j=lo;
  while(j<hi&&pupBrightness(128,j)<=v)++j;
  if(j==hi)out[v]=v<128?128:255;
  else if(j==0)out[v]=0;
  else {int a=v-pupBrightness(128,j-1),b=pupBrightness(128,j)-v;
   out[v]=uint8_t(v<128?(a<b?j-1:j):(b<a?j:j-1));}
 }
 return out;
}
inline int pupLuminance(uint16_t w){return (29*((w&31)<<3)+60*(((w>>5)&31)<<3)+11*(((w>>10)&31)<<3))/100;}
inline std::optional<PupPalette> recolourPup(const std::vector<uint8_t>& raw,const std::vector<PupColour>& params,unsigned count){
 auto t=decodePup(raw);
 if(!count||count>256)throw std::invalid_argument("PUP source palette count");
 unsigned slots=std::min<unsigned>(raw[0],params.size());
 auto active=[](const PupColour& p){return p!=PupColour{};};
 bool any=false;for(unsigned s=0;s<slots;++s)any|=active(params[s]);
 if(!any)return std::nullopt;
 auto words=t.palette;
 for(auto& w:words)if(((w&0x7fff)&~0x0421)==0)w=0x0421;
 const auto source=words;
 static const auto inverse=pupInverseBrightness();
 for(unsigned s=0;s<slots;++s){
  std::vector<unsigned> selected;int sum=0;
  for(unsigned i=0;i<count;++i)if(raw[0x10+256*s+i]&&source[i]!=0x03e0&&source[i]!=0x83e0){selected.push_back(i);sum+=pupLuminance(source[i]);}
  if(selected.empty())continue;
  int delta=128-inverse[sum/selected.size()];
  for(auto i:selected){
   if(!active(params[s])){words[i]=source[i];continue;}
   int l=pupLuminance(source[i])+delta;if(l<0||l>255)l=255;
   uint16_t w=0;for(unsigned k=0;k<3;++k)w|=uint16_t((pupBrightness(params[s][k]*l/255,params[s][3])>>3)<<(5*k));
   words[i]=w?w:0x0421;
  }
 }
 return words;
}
// PUP render output uses binary alpha; no blending approximation is needed.
inline void compositePup(std::vector<uint8_t>& base,unsigned width,unsigned height,const PupTexture& layer,const PupPalette* palette=nullptr,bool recoloured=false){
 if(width!=layer.width||height!=layer.height||uint64_t(width)*height*4!=base.size())throw std::invalid_argument("PUP layer dimensions");
 auto rgba=renderPup(layer,palette,true,recoloured);
 for(size_t i=0;i<rgba.size();i+=4)if(rgba[i+3])std::copy_n(rgba.begin()+i,4,base.begin()+i);
}
}

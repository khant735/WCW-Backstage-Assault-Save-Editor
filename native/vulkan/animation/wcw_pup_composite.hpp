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
// Original runtime table at 0x8012DEC0, identical in four Jarrett CAW captures.
// SHA256: 3cea15b1f509f810898f67f75f8a97d6e9abb7bbc41363d1d97d55f965a7031c
inline constexpr std::array<uint8_t,256> pupInverseBrightness(){
 return {
  0,1,2,3,3,4,5,5,6,7,7,8,9,9,10,11,
  11,12,13,14,14,15,16,16,17,18,19,19,20,21,22,22,
  23,24,25,25,26,27,28,29,29,30,31,32,32,33,34,35,
  36,37,37,38,39,40,41,42,42,43,44,45,46,47,48,48,
  49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,
  65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,81,
  82,83,84,85,87,88,89,90,92,93,94,95,97,98,100,101,
  102,104,105,107,108,110,111,113,115,116,118,120,122,124,126,128,
  128,133,135,137,139,140,142,144,145,147,148,150,151,153,154,155,
  157,158,160,161,162,163,165,166,167,168,170,171,172,173,174,176,
  177,178,179,180,181,182,183,184,185,186,187,188,189,190,192,192,
  193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,
  208,209,210,211,212,213,214,214,215,216,217,218,219,219,220,221,
  222,223,224,224,225,226,227,227,228,229,230,231,231,232,233,234,
  234,235,236,237,237,238,239,240,240,241,242,242,243,244,245,245,
  246,247,247,248,249,249,250,251,251,252,253,253,254,255,255,255
 };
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

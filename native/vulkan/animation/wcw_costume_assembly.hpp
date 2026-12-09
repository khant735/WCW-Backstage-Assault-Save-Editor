#pragma once
#include "wcw_costume_regions.hpp"
#include "wcw_palette_bank.hpp"
#include <map>
namespace wcw {
using ColourSpec=std::pair<unsigned,unsigned>;
inline std::vector<PupColour> costumeColours(const std::vector<uint8_t>& p,unsigned group){
 static const std::map<unsigned,ColourSpec> groups={{2,{0x2c,2}},{3,{0x34,1}},{4,{0x38,2}},{5,{0x40,3}},{6,{0x4c,2}},{7,{0x54,1}},{9,{0x58,2}},{10,{0x60,2}},{11,{0x68,1}},{12,{0x6c,2}},{13,{0x74,2}},{14,{0x7c,3}},{15,{0x88,2}},{16,{0x90,2}},{18,{0x98,1}},{22,{0x9c,3}},{23,{0xa8,1}},{24,{0xac,1}},{25,{0xb0,2}},{26,{0xb8,1}},{27,{0xbc,1}},{28,{0xc0,3}},{29,{0xcc,2}},{30,{0xd4,2}},{34,{0xdc,1}},{35,{0xe0,1}},{36,{0xe4,1}},{37,{0xe8,1}},{38,{0xec,2}}};
 if(p.size()!=246)throw std::invalid_argument("Costume preset");
 auto [offset,count]=groups.at(group);std::vector<PupColour> out;
 for(unsigned i=0;i<count;++i){PupColour c{};std::copy_n(p.begin()+offset+4*i,4,c.begin());
 if(c==PupColour{0x94,0x10,0x10,0}||c==PupColour{0x29,0x52,0xd6,0x80}||c==PupColour{5,0x17,4,0})c={};
 out.push_back(c);}return out;
}
inline std::string costumeMember(std::string n){
 auto p=n.rfind('/');if(p!=std::string::npos)n.erase(0,p+1);
 p=n.find("] ");if(p!=std::string::npos)n.erase(0,p+2);
 for(auto& c:n)c=char(std::tolower(static_cast<unsigned char>(c)));return n;
}
inline ColourSpec familyColour(const std::string& f){
 static const std::map<std::string,ColourSpec> m=[]{
 std::map<std::string,ColourSpec> x={{"face_1",{2,12}},{"hair_0",{3,20}},{"hair_1",{3,20}},{"headb0",{4,15}},{"masks0",{5,25}},{"tatne0",{6,2}},{"glass0",{7,10}},{"tatba0",{9,8}},{"tatch0",{10,8}},{"faceh0",{11,10}},{"earri0",{12,5}},{"neck20",{15,10}}};
 auto add=[&](std::string prefix,unsigned n,unsigned g,unsigned c){for(unsigned i=0;i<n;++i)x[prefix+std::to_string(i)]={g,c};};
 add("tshir",6,13,32);add("jacke",6,14,32);
 for(unsigned i=4;i<6;++i){x["tshir"+std::to_string(i)].second=25;x["jacke"+std::to_string(i)].second=25;}
 add("neckl",3,15,10);add("neckt",2,16,10);add("glove",2,22,22);add("armmi",4,23,22);add("elbwp",2,24,15);add("armba",2,25,22);add("pants",3,28,25);add("belts",2,29,15);add("pantp",2,30,25);add("boots",3,38,25);return x;}();
 auto i=m.find(f);return i==m.end()?ColourSpec{}:i->second;
}
struct CostumeLayer{std::string path;std::vector<uint8_t> raw;};
struct CostumeImage{unsigned width=0,height=0;std::vector<uint8_t> rgba;};
// Retain original indices, source palette and recoloured palette before display conversion.
// Auxiliary arrays here retain the asset masks, not the unresolved runtime bank mapping.
struct PreparedCostumeLayer {
 PupTexture texture;
 CostumePaletteBank bank;
 bool recoloured=false;
};
inline PreparedCostumeLayer prepareCostumeLayer(const std::vector<uint8_t>& raw,
 const std::vector<PupColour>& colours={},unsigned count=0){
 PreparedCostumeLayer out{};
 out.texture=decodePup(raw);
 out.bank.paletteA=out.texture.palette;
 out.bank.paletteB=out.bank.paletteA;
 for(unsigned k=0;k<raw[0];++k)
  copyPaletteRange(out.bank.auxiliary[k],0,[&]{
   std::array<uint8_t,256> mask{};
   std::copy_n(raw.begin()+0x10+256*k,256,mask.begin());return mask;
  }(),0,256);
 if(count){auto pal=recolourPup(raw,colours,count);
  if(pal){out.bank.paletteB=*pal;out.recoloured=true;}}
 return out;
}
inline std::array<CostumeImage,11> assembleCostume(const std::array<PupTexture,8>& bases,const PupPalette& skin,const std::vector<CostumeLayer>& layers,const std::vector<uint8_t>& preset){
 std::vector<std::string> paths;for(auto& l:layers)paths.push_back(l.path);
 auto spans=partitionCostume(paths,preset);std::array<CostumeImage,11> out{};
 for(unsigned r=0;r<11;++r){
 auto [first,end]=spans[r];auto& im=out[r];int b=costumeRegions[r].base;
 if(b>=0){auto& t=bases[b];im={t.width,t.height,renderPup(t,&skin)};}
 std::vector<ColourSpec> specs;std::vector<std::string> names;
 for(size_t i=first;i<end;++i){auto n=costumeMember(paths[i]);auto f=n.substr(0,6);names.push_back(n);auto s=familyColour(f);
 if(f=="lgoch0"&&r==2)s={18,16};
 if(f.rfind("tatar",0)==0&&r>=4&&r<=7)s={26+(r-4)%2,5};
 specs.push_back(s);}
 for(unsigned kind=0;kind<2;++kind){unsigned g=kind?36:34,c=kind?7:3;std::vector<size_t> ids;
 for(size_t i=0;i<names.size();++i)if(names[i].rfind(kind?"kneep":"tatle",0)==0)ids.push_back(i);
 if(ids.size()==2){specs[ids[0]]={g,c};specs[ids[1]]={g+1,c};}
 else if(ids.size()==1){auto i=ids[0];unsigned sel=std::stoi(names[i].substr(6,2),nullptr,16);bool a=preset[g]==sel,both=preset[g+1]==sel;
 if(a&&(!both||costumeColours(preset,g)==costumeColours(preset,g+1)))specs[i]={g,c};
 else if(!a&&both)specs[i]={g+1,c};}}
 for(size_t i=first;i<end;++i){auto& raw=layers[i].raw;auto [g,c]=specs[i-first];
 auto prepared=prepareCostumeLayer(raw,g?costumeColours(preset,g):std::vector<PupColour>{},g?c:0);
 const auto& t=prepared.texture;
 const auto* pal=prepared.recoloured?&prepared.bank.paletteB:nullptr;
 if(im.rgba.empty())im={t.width,t.height,renderPup(t,pal,true,prepared.recoloured)};
 else compositePup(im.rgba,im.width,im.height,t,pal,prepared.recoloured);}
 }
 return out;
}
}

#pragma once
#include "roster_composite.hpp"
#include "pup_descriptor_compositor.hpp"
namespace wcw {
// Resolve archive layers in their original region order, preserving repeated families.
class PupRosterResolver {
 const CostumeResources& costume_;
 const SkinResources& skin_;
 std::vector<LayerSpan> spans_;
 std::array<std::size_t,12> cursors_{};
 std::vector<std::vector<std::optional<ColourSpec>>> specs_;
 static unsigned legacy(unsigned r){return r<2?0:r-1;}
public:
 PupRosterResolver(const CostumeResources& c,const SkinResources& s):costume_(c),skin_(s){
  if(s.layers.size()!=8)throw std::runtime_error("Skin layer count");
  std::vector<std::string> names;for(auto& a:c.textures)names.push_back(a.name);
  spans_=partition_costume_layers(names,c.preset);
  for(unsigned r=0;r<spans_.size();++r){
   auto [a,b]=spans_[r];
   specs_.push_back(region_specs(r,std::vector<std::string>(names.begin()+a,names.begin()+b),c.preset));
  }
  for(unsigned r=0;r<12;++r)cursors_[r]=spans_.at(legacy(r)).first;
 }
 std::optional<IndexedPup> operator()(unsigned r,std::size_t,const IndexedDescriptor& d){
  if(r>=12)throw std::runtime_error("Resolver region");
  if(d.family.starts_with("skint")){
   if(d.family.size()!=6||d.family[5]<'0'||d.family[5]>'7')throw std::runtime_error("Skin descriptor");
   return decode_indexed_pup(RosterResources::decoded(skin_.layers.at(d.family[5]-'0').data),skin_.palette);
  }
  if(d.family.empty())return {};
  // Secondary head reuses the primary inventory; necklace variant needs a separate source.
  if(r==1&&d.family=="neck20"){
   auto& cursor=cursors_[r];auto end=spans_.at(0).second;
   if(cursor<end&&costume_.textures[cursor].name.starts_with("neckl2"))
    throw std::runtime_error("Secondary head necklace variant requires archive resolution");
   return {};
  }
  auto l=legacy(r);auto [first,end]=spans_.at(l);auto& cursor=cursors_[r];
  if(cursor>=end||!costume_.textures[cursor].name.starts_with(d.family))return {};
  auto index=cursor++;
  auto raw=RosterResources::decoded(costume_.textures[index].data);
  std::vector<std::uint8_t> palette;
  if(is_skin_detail(d.family))palette=skin_detail_palette(raw,skin_.palette);
  else if(auto spec=specs_.at(l).at(index-first))
   palette=masked_palette(raw,colour_parameters(costume_.preset,spec->first),spec->second);
  return decode_indexed_pup(raw,palette);
 }
 void require_consumed(unsigned r)const{
  if(r>=12||cursors_[r]!=spans_.at(legacy(r)).second)
   throw std::runtime_error("Unconsumed costume layers in region "+std::to_string(r));
 }
};
}

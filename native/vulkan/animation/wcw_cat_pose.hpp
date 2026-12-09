#pragma once
#include "wcw_cat_native.hpp"
#include "wcw_skeletal_rotation.hpp"
#include "wcw_original_hierarchy.hpp"
namespace wcw {
using PoseRotations=std::array<Rotation,27>;
// Original descriptor matrices are in record order; mesh poses use group order.
inline PoseRotations originalBaseRotations(const TrigTable& trig){
 PoseRotations base{};
 for(const auto& h:hierarchy)
  base[h.group]=skeletalRotation(h.values[0],h.values[1],h.values[2],trig);
 return base;
}
inline Rotation multiplyPose(const Rotation& a,const Rotation& b){Rotation c{};for(int i=0;i<3;i++)for(int j=0;j<3;j++){int64_t s=0;for(int k=0;k<3;k++)s+=int64_t(a[i][k])*b[k][j];const int64_t q=s>=0?s/4096:-((-s+4095)/4096);c[i][j]=static_cast<int16_t>(std::clamp<int64_t>(q,-32768,32767));}return c;}
// Base matrices must already be selected using the original static/runtime maps.
inline PoseRotations samplePose(const CatNative& cat,uint32_t tick,const PoseRotations& base,const Rotation& root,const TrigTable& trig){std::array<std::array<int16_t,3>,27> angles{};for(size_t i=0;i<cat.channels().size();i++){auto word=cat.channels()[i].word;unsigned j=word>>27,c=(word>>25)&3;if(j>=27||c>=3)throw std::runtime_error("unsupported CAT channel");if(j==26)continue;angles[j][c]=int16_t(int64_t(cat.sample(i,tick))*128/360);}PoseRotations out{};for(auto h:hierarchy){unsigned j=h.group;if(h.parent<0){out[j]=root;continue;}auto a=angles[j];out[j]=multiplyPose(out[hierarchy[h.parent].group],multiplyPose(base[j],skeletalRotation(a[0],a[1],a[2],trig)));}return out;}
}

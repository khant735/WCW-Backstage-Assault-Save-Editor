#pragma once
#include "wcw_cat_pose.hpp"
#include "wcw_joint_composition.hpp"
namespace wcw {
struct JointTransform { Rotation rotation; Position translation; };
using SkeletonTransforms = std::array<JointTransform,27>;
// Static candidate bind pose; only use with geometry exported in this pose.
inline SkeletonTransforms staticBindTransforms(const PoseRotations& base,const JointTransform& root,const JointPositions& offsets=originalOffsets){
 PoseRotations world{};
 for(const auto& h:hierarchy){
  const auto g=h.group;
  world[g]=h.parent<0?root.rotation:multiplyPose(world[hierarchy[h.parent].group],base[g]);
 }
 auto positions=composePositions(world,root.translation,offsets);
 SkeletonTransforms result{};
 for(size_t j=0;j<result.size();++j)result[j]={world[j],positions[j]};
 return result;
}
inline SkeletonTransforms sampleTransforms(const CatNative& cat,uint32_t tick,const PoseRotations& base,const JointTransform& root,const TrigTable& trig,const JointPositions& offsets) {
 auto rotations=samplePose(cat,tick,base,root.rotation,trig);
 auto positions=composePositions(rotations,root.translation,offsets);
 SkeletonTransforms result{};
 for(size_t j=0;j<result.size();++j) result[j]={rotations[j],positions[j]};
 return result;
}
inline Position transformVertex(const JointTransform& joint,const Position& local) {
 Position result{};
 for(int i=0;i<3;++i){int64_t sum=0;for(int j=0;j<3;++j)sum+=int64_t(joint.rotation[i][j])*local[j];result[i]=joint.translation[i]+floorQ12(sum);}
 return result;
}
}

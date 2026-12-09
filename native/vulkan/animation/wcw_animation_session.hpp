#pragma once
#include "wcw_group_binding.hpp"
#include "../mesh_buffers.hpp"
#include <optional>
namespace wcw {
class AnimationSession {
 MeshData source;
 std::vector<BoundCorner> corners;
 CatNative clip;
 PoseRotations base;
 JointTransform root;
 TrigTable trig;
 JointPositions offsets;
public:
 AnimationSession(const MeshData& mesh,const std::vector<uint8_t>& groups,
 const SkeletonTransforms& bind,CatNative animation,const PoseRotations& rotations,
 const JointTransform& rootTransform,const TrigTable& table,const JointPositions& jointOffsets,
 std::optional<int32_t> normalizationQ16=std::nullopt):
 source(mesh),corners(bindWorldCorners(source,groups,bind)),clip(std::move(animation)),
 base(rotations),root(rootTransform),trig(table),offsets(jointOffsets){
 // Captured root matrices are already scaled; only normalize explicit unscaled input.
 if(normalizationQ16)root.rotation=scaledBaseRotation(root.rotation,*normalizationQ16);
 }
 uint32_t durationTicks()const{return uint32_t(clip.duration())*2184u;}
 MeshData frame(uint32_t tick)const{
  if(tick>=durationTicks())throw std::out_of_range("Animation tick");
  return poseMesh(source,corners,sampleTransforms(clip,tick,base,root,trig,offsets));
 }
 // Renderer must finish previous draws before calling this method.
 void uploadFrame(MeshBuffers& buffers,uint32_t tick)const{
  auto posed=frame(tick);
  buffers.updateVertices(posed.vertices);
 }
};
}

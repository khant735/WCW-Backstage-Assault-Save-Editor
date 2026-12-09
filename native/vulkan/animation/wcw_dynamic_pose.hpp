#pragma once
#include "wcw_group_binding.hpp"
#include "../mesh_buffers.hpp"
namespace wcw {
// Single graphics queue baseline. Caller serializes queue access and must
// ensure no other queue references these buffers. No topology optimization.
class DynamicPoseMesh {
 MeshData source;
 std::vector<BoundCorner> binding;
 VkQueue graphicsQueue;
 MeshBuffers buffers;
public:
 DynamicPoseMesh(VkPhysicalDevice gpu,VkDevice dev,VkQueue queue,VkCommandPool pool,
 const MeshData& mesh,const std::vector<uint8_t>& groups,const SkeletonTransforms& bind):
 source(mesh),binding(bindWorldCorners(source,groups,bind)),graphicsQueue(queue),
 buffers(gpu,dev,source,3,queue,pool,true){
 if(!graphicsQueue)throw std::invalid_argument("Animation requires graphics queue");
 }
 void update(const SkeletonTransforms& pose){
  auto frame=poseMesh(source,binding,pose);
  if(vkQueueWaitIdle(graphicsQueue)!=VK_SUCCESS)
   throw std::runtime_error("Wait for previous animated draw failed");
  buffers.updateVertices(frame.vertices);
 }
 void sample(const CatNative& cat,uint32_t tick,const PoseRotations& base,
 const JointTransform& root,const TrigTable& trig,const JointPositions& offsets){
  update(sampleTransforms(cat,tick,base,root,trig,offsets));
 }
 void bind(VkCommandBuffer cmd)const{buffers.bind(cmd);}
 uint32_t indexCount()const{return buffers.indexCount;}
 // Owner must wait for pending draws before destroying this object.
};
}

#pragma once
#include "mesh_data.hpp"
#include <algorithm>
#include <cstring>
#include <utility>

namespace wcw {
// CPU-side animation state. All GPU slots start with the same original
// vertices, and each must receive the latest pose before it is submitted.
// Slots are indexed by in-flight fence, never by swapchain image index.
class AnimatedPose {
 std::vector<MeshVertex> vertices_;
 std::array<bool,3> dirty_{};
 unsigned slots_=0;
 void checkSlot(unsigned slot)const {
  if(slot>=slots_)throw std::out_of_range("Invalid animated frame slot");
 }
public:
 AnimatedPose()=default;
 AnimatedPose(std::vector<MeshVertex> vertices,unsigned slots):vertices_(std::move(vertices)),slots_(slots){
  if(vertices_.empty()||slots<1||slots>dirty_.size())throw std::invalid_argument("Invalid animated frame slots");
 }
 bool active()const{return slots_!=0;}
 const std::vector<MeshVertex>& vertices()const{return vertices_;}
 void update(const float* xyz,size_t count){
  if(!active()||!xyz||count!=vertices_.size())throw std::runtime_error("Animated position count mismatch");
  // Validate the entire pose before changing any vertex or dirty flag.
  for(size_t i=0;i<count*3;++i)if(!std::isfinite(xyz[i]))throw std::runtime_error("Invalid animated position");
  for(size_t i=0;i<count;++i)std::memcpy(vertices_[i].position,xyz+3*i,sizeof(vertices_[i].position));
  std::fill_n(dirty_.begin(),slots_,true);
 }
 bool needsUpload(unsigned slot)const{checkSlot(slot);return dirty_[slot];}
 void uploaded(unsigned slot){checkSlot(slot);dirty_[slot]=false;}
};
}

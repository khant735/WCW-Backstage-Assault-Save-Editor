#include "animated_pose.hpp"
#include <iostream>
#include <limits>
#include <cstring>

using namespace wcw;
static void expect(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
template<class F>static void rejects(F call){try{call();}catch(const std::exception&){return;}throw std::runtime_error("Invalid pose accepted");}
static bool sameAttributes(const MeshVertex& a,const MeshVertex& b){
 return !std::memcmp(a.uv,b.uv,sizeof(a.uv))&&!std::memcmp(a.rgba,b.rgba,sizeof(a.rgba))&&
        a.tpage==b.tpage&&a.clut==b.clut&&!std::memcmp(a.atlasRect,b.atlasRect,sizeof(a.atlasRect))&&a.addressMode==b.addressMode;
}
int main(){
 // Two coincident source corners with distinct UVs simulate a CAT seam.
 // Neither vertex may be merged or reordered by the animated path.
 MeshVertex a{},b{};a.uv[0]=.25f;b.uv[0]=.75f;b.rgba[1]=128;b.tpage=4;b.clut=1;
 a.atlasRect[2]=.5f;b.atlasRect[3]=.75f;a.addressMode=1;b.addressMode=2;
 std::vector<MeshVertex> rest{a,b};
 rejects([&]{AnimatedPose bad(rest,0);});
 rejects([&]{AnimatedPose bad(rest,4);});
 rejects([&]{AnimatedPose bad({},2);});
 AnimatedPose inactive;float invalid[6]{};
 rejects([&]{inactive.update(invalid,2);});
 for(unsigned count=1;count<=3;++count){
  AnimatedPose pose(rest,count);
  std::vector<std::vector<MeshVertex>> resident(count,rest);
  unsigned uploads=0;
  auto submit=[&](unsigned slot){
   if(pose.needsUpload(slot)){resident.at(slot)=pose.vertices();pose.uploaded(slot);++uploads;}
   expect(!std::memcmp(resident[slot][0].position,pose.vertices()[0].position,12),"stale slot vertex 0");
   expect(!std::memcmp(resident[slot][1].position,pose.vertices()[1].position,12),"stale slot vertex 1");
   for(unsigned i=0;i<2;++i)expect(sameAttributes(resident[slot][i],rest[i]),"texture or material changed");
  };
  for(unsigned slot=0;slot<count;++slot)submit(slot);
  expect(uploads==0,"initial slot was unnecessarily uploaded");
  // Multiple updates can arrive before the next present; only newest pose is needed.
  float xyz[]{1,2,3,-1,-2,-3};
  pose.update(xyz,2);xyz[0]=4;xyz[3]=-4;pose.update(xyz,2);
  submit(0);expect(uploads==1,"slot zero upload");
  for(unsigned slot=1;slot<count;++slot)expect(pose.needsUpload(slot),"other slot lost dirty flag");
  submit(0);expect(uploads==1,"paused pose unnecessarily uploaded again");
  for(unsigned slot=1;slot<count;++slot)submit(slot);
  expect(uploads==count,"all slots must receive a paused pose");
  // Invalid updates must not alter current pose or slot dirtiness.
  xyz[5]=std::numeric_limits<float>::quiet_NaN();
  rejects([&]{pose.update(xyz,2);});
  rejects([&]{pose.update(xyz,1);});
  rejects([&]{pose.update(nullptr,2);});
  rejects([&]{pose.needsUpload(count);});
  for(unsigned slot=0;slot<count;++slot)expect(!pose.needsUpload(slot),"invalid update dirtied a GPU slot");
  expect(pose.vertices()[0].position[0]==4&&pose.vertices()[1].position[2]==-3,"invalid update modified pose");
  // Exercise continuous rotation of every supported frame-slot count.
  for(unsigned frame=0;frame<1000;++frame){
   xyz[0]=float(frame);xyz[3]=-float(frame);xyz[5]=0;
   pose.update(xyz,2);submit(frame%count);
   expect(pose.vertices()[0].position[0]==float(frame),"latest pose lost");
  }
  for(unsigned slot=0;slot<count;++slot)submit(slot);
  std::cout<<count<<" in-flight slot(s): independent corner positions, latest pose, unchanged attributes and pause reuse passed\n";
 }
}

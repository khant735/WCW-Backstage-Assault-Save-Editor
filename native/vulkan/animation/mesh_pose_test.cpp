#include "wcw_group_binding.hpp"
#include "wcw_q12_rotation.hpp"
#include <cstdio>
#include <cstring>
int main(){
 try {
 const wcw::Rotation identity={{{4096,0,0},{0,4096,0},{0,0,4096}}};
 for(int q:{63715,72817,65536,0}){
  auto expected=identity;
  for(int i=0;i<3;++i)expected[i][i]=int16_t(q/16);
  if(wcw::scaledBaseRotation(identity,q)!=expected)
   throw std::runtime_error("normalization diagonal mismatch");
 }
 const wcw::Rotation signedBase={{{-1,1,-4096},{4096,32767,-32768},{0,0,4096}}};
 auto normalized=wcw::scaledBaseRotation(signedBase,63715);
 if(normalized[0][0]!=-1||normalized[0][1]!=0||normalized[0][2]!=-3982)
  throw std::runtime_error("signed normalization rounding mismatch");
 auto saturated=wcw::scaledBaseRotation(signedBase,131072);
 if(saturated[1][1]!=32767||saturated[1][2]!=-32768)
  throw std::runtime_error("normalization saturation mismatch");
 for(int q:{-1,524288}){
  bool invalid=false;
  try{wcw::scaledBaseRotation(identity,q);}catch(const std::invalid_argument&){invalid=true;}
  if(!invalid)throw std::runtime_error("invalid normalization accepted");
 }
 if(wcw::multiplyPose(identity,signedBase)!=signedBase)
  throw std::runtime_error("identity pose composition mismatch");
 const wcw::Rotation doubled={{{8192,0,0},{0,8192,0},{0,0,8192}}};
 if(wcw::multiplyPose(doubled,signedBase)!=saturated)
  throw std::runtime_error("pose composition saturation mismatch");
 std::array<bool,27> seen{};
 for(size_t i=0;i<wcw::hierarchy.size();++i){
  const auto h=wcw::hierarchy[i];
  if(h.group<0||h.group>=27||seen[h.group]||
     (i==0?(h.parent!=-1||h.group!=26):(h.parent<0||size_t(h.parent)>=i)))
   throw std::runtime_error("invalid hierarchy ordering");
  seen[h.group]=true;
 }
 wcw::PoseRotations bases{};
 for(auto& b:bases)b=identity;
 wcw::JointPositions offsets{};
 offsets[1]={10,0,0}; offsets[2]={0,20,0};
 wcw::JointTransform root{doubled,{100,200,300}};
 auto staticPose=wcw::staticBindTransforms(bases,root,offsets);
 if(staticPose[26].translation!=root.translation||
    staticPose[1].translation!=wcw::Position{120,200,300}||
    staticPose[2].translation!=wcw::Position{120,240,300})
  throw std::runtime_error("static bind translation mismatch");
 for(const auto& joint:staticPose)
  if(joint.rotation!=doubled)throw std::runtime_error("static bind rotation mismatch");
 wcw::MeshData mesh;
 std::array<wcw::MeshVertex,4> corners{};
 corners[0].uv[0]=0.25f; corners[0].clut=0x4060;
 mesh.append(corners,3);
 wcw::SkeletonTransforms pose{};
 for(auto& j:pose) j.rotation={{{4096,0,0},{0,4096,0},{0,0,4096}}};
 pose[1].translation={10,20,30};
 pose[2].rotation={{{0,-4096,0},{4096,0,0},{0,0,4096}}};
 std::vector<wcw::BoundCorner> binding={{1,{1,2,3}},{2,{4,5,6}},{26,{7,8,9}}};
 auto out=wcw::poseMesh(mesh,binding,pose);
 if(out.vertices[0].position[0]!=11||out.vertices[0].position[1]!=22||out.vertices[0].position[2]!=33||
 out.vertices[1].position[0]!=-5||out.vertices[1].position[1]!=4||out.vertices[1].position[2]!=6||
 out.vertices[2].position[0]!=7||out.indices!=mesh.indices)
 throw std::runtime_error("incorrect transformed geometry");
 for(size_t i=0;i<mesh.vertices.size();++i){
 auto a=mesh.vertices[i];auto b=out.vertices[i];
 if(std::memcmp(a.uv,b.uv,sizeof(a.uv))||std::memcmp(a.rgba,b.rgba,sizeof(a.rgba))||
 a.clut!=b.clut||a.tpage!=b.tpage||a.addressMode!=b.addressMode||
 std::memcmp(a.atlasRect,b.atlasRect,sizeof(a.atlasRect)))
 throw std::runtime_error("material attributes changed");
 }
 auto recovered=wcw::bindWorldCorners(out,{1,2,26},pose);
 for(size_t i=0;i<binding.size();++i)
  if(recovered[i].group!=binding[i].group||recovered[i].local!=binding[i].local)
   throw std::runtime_error("bind pose round trip failed");
 // Exact Q12 scaled rotations with integer-representable world positions.
 pose[1].rotation={{{8192,0,0},{0,2048,0},{0,0,6144}}};
 pose[2].rotation={{{0,-8192,0},{2048,0,0},{0,0,4096}}};
 binding[0].local={2,4,6};
 binding[1].local={4,6,8};
 auto scaled=wcw::poseMesh(mesh,binding,pose);
 if(scaled.vertices[0].position[0]!=14||scaled.vertices[0].position[1]!=22||
    scaled.vertices[0].position[2]!=39||scaled.vertices[1].position[0]!=-12||
    scaled.vertices[1].position[1]!=2||scaled.vertices[1].position[2]!=8)
  throw std::runtime_error("scaled forward transform failed");
 auto scaledRecovered=wcw::bindWorldCorners(scaled,{1,2,26},pose);
 for(size_t i=0;i<binding.size();++i)
  if(scaledRecovered[i].local!=binding[i].local)
   throw std::runtime_error("scaled bind round trip failed");
 pose[1].rotation={};
 bool singularRejected=false;
 try{wcw::bindWorldCorners(scaled,{1,2,26},pose);}
 catch(const std::runtime_error&){singularRejected=true;}
 if(!singularRejected)throw std::runtime_error("singular matrix accepted");
 bool rejected=false;binding[0].group=27;
 try{wcw::poseMesh(mesh,binding,pose);}catch(const std::invalid_argument&){rejected=true;}
 if(!rejected)throw std::runtime_error("invalid group accepted");
 binding.pop_back();rejected=false;
 try{wcw::poseMesh(mesh,binding,pose);}catch(const std::invalid_argument&){rejected=true;}
 if(!rejected)throw std::runtime_error("invalid binding size accepted");
 std::puts("PASS: skeletal mesh pose");return 0;
 }catch(const std::exception& e){std::puts(e.what());return 1;}
}

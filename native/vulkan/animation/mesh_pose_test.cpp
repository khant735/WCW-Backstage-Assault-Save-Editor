#include "wcw_group_binding.hpp"
#include <cstdio>
#include <cstring>
int main(){
 try {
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
 bool rejected=false;binding[0].group=27;
 try{wcw::poseMesh(mesh,binding,pose);}catch(const std::invalid_argument&){rejected=true;}
 if(!rejected)throw std::runtime_error("invalid group accepted");
 binding.pop_back();rejected=false;
 try{wcw::poseMesh(mesh,binding,pose);}catch(const std::invalid_argument&){rejected=true;}
 if(!rejected)throw std::runtime_error("invalid binding size accepted");
 std::puts("PASS: skeletal mesh pose");return 0;
 }catch(const std::exception& e){std::puts(e.what());return 1;}
}

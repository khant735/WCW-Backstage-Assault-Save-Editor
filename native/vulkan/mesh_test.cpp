#include "frame_readback.hpp"
#include "candidate_mesh.hpp"
#include "mesh_optimization.hpp"
#include "mesh_texture_binding.hpp"
#include "offscreen_target.hpp"
#include "mesh_pipeline.hpp"
#include <cstdio>
int main(int argc,char** argv){
 try{
 if(argc==2){auto mesh=wcw::loadCandidateMesh(argv[1]);std::printf("Original candidate: %zu corners, %zu triangles\n",mesh.vertices.size(),mesh.indices.size()/3);return 0;}
 wcw::MeshData m;std::array<wcw::MeshVertex,4> p{};
 for(unsigned i=0;i<4;++i){p[i].position[0]=float(i);p[i].uv[0]=float(i*16);p[i].rgba[0]=128;p[i].tpage=0xb8;p[i].clut=0x4060;}
 m.append(p,4);p[0].uv[0]=99;m.append(p,3);
 if(m.vertices.size()!=7||m.indices!=std::vector<uint32_t>{0,1,2,2,1,3,4,5,6}||m.vertices[0].uv[0]!=0||m.vertices[4].uv[0]!=99||m.vertices[4].clut!=0x4060)throw std::runtime_error("mesh topology or attributes");
 bool rejected=false;try{m.append(p,5);}catch(const std::invalid_argument&){rejected=true;}
 if(!rejected)throw std::runtime_error("invalid polygon accepted");
 auto original=m;
 m.deduplicate();
 if(m.vertices.size()!=5)throw std::runtime_error("deduplication lost seam or failed to merge");
 wcw::optimizeVertexFetch(m);
 if(m.indices.size()!=original.indices.size())throw std::runtime_error("primitive count changed");
 for(size_t i=0;i<m.indices.size();++i){
  const auto& a=original.vertices.at(original.indices[i]);const auto& b=m.vertices.at(m.indices[i]);
  if(std::memcmp(a.position,b.position,sizeof(a.position))||std::memcmp(a.uv,b.uv,sizeof(a.uv))||std::memcmp(a.rgba,b.rgba,sizeof(a.rgba))||a.tpage!=b.tpage||a.clut!=b.clut||std::memcmp(a.atlasRect,b.atlasRect,sizeof(a.atlasRect))||a.addressMode!=b.addressMode)throw std::runtime_error("optimized corner changed");
 }
 std::puts("PASS: mesh topology, corner attributes, deduplication and vertex fetch");return 0;
 }catch(const std::exception& e){std::puts(e.what());return 1;}
}

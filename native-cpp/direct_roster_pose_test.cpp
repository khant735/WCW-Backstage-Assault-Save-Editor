#include "roster_animation_scene.hpp"
#include "../native/vulkan/candidate_mesh.hpp"
#include "../native/vulkan/animated_pose.hpp"
#include <iostream>
#include <chrono>

using namespace wcw;
static void expect(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static size_t checkPlayback(RosterPlayback playback,const std::filesystem::path& file){
 auto corners=triangulate(playback.mesh);
 double extent=0;
 std::array<double,3> center{};
 for(unsigned j=0;j<3;++j){
  center[j]=(playback.bounds.lo[j]+playback.bounds.hi[j])*.5;
  extent=std::max(extent,playback.bounds.hi[j]-playback.bounds.lo[j]);
 }
 expect(extent>0,"Invalid bounds");
 for(auto& v:playback.mesh.vertices)for(unsigned j=0;j<3;++j)v[j]=(v[j]-center[j])/extent;
 auto payload=make_vulkan_mesh(playback.mesh,playback.textures);
 {std::ofstream f(file,std::ios::binary);f.write(reinterpret_cast<const char*>(payload.payload.data()),payload.payload.size());expect(bool(f),"WCM write failed");}
 auto mesh=loadCandidateMesh(file.string());
 expect(mesh.vertices.size()==3*corners.size()&&mesh.indices.size()==mesh.vertices.size(),"Triangle corner count mismatch");
 size_t i=0;
 for(auto& t:corners)for(auto c:t.corners){
  expect(mesh.indices[i]==i,"Animated corner order changed");
  auto v=playback.mesh.vertices.at(c.vertex);
  for(unsigned j=0;j<3;++j)expect(mesh.vertices[i].position[j]==float(v[j]),"Rest position mismatch");
  ++i;
 }
 AnimatedPose pose(mesh.vertices,2);
 for(auto tick:{0u,(playback.ticks/2184/2)*2184,playback.ticks-2184}){
  auto vertices=playback.pose(tick);
  std::vector<float> xyz;
  for(auto& t:corners)for(auto c:t.corners)for(unsigned j=0;j<3;++j)xyz.push_back(float((vertices.at(c.vertex)[j]-center[j])/extent));
  pose.update(xyz.data(),xyz.size()/3);
  for(size_t k=0;k<mesh.vertices.size();++k){
   expect(!std::memcmp(pose.vertices()[k].position,xyz.data()+3*k,12),"Animated position order mismatch");
   expect(!std::memcmp(pose.vertices()[k].uv,mesh.vertices[k].uv,8),"UV changed");
   expect(!std::memcmp(pose.vertices()[k].atlasRect,mesh.vertices[k].atlasRect,16),"Atlas region changed");
   expect(pose.vertices()[k].addressMode==mesh.vertices[k].addressMode,"Address mode changed");
  }
  for(unsigned slot=0;slot<2;++slot){expect(pose.needsUpload(slot),"Slot not marked dirty");pose.uploaded(slot);}
 }
 return corners.size()*3;
}
int main(int argc,char** argv){
 if(argc!=2){std::cerr<<"Usage: direct_roster_pose_test <original PS1 disc BIN or CUE>\n";return 2;}
 auto dir=std::filesystem::temp_directory_path()/("wcw-direct-pose-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 if(!std::filesystem::create_directory(dir))return 2;
 try{
  PSXDisc disc(argv[1]);RosterModelBuilder builder(disc);RosterClipCatalog catalog(disc);
  unsigned costumes=0;size_t corners=0;
  for(unsigned row=0;row<64;++row){
   auto clips=catalog.assigned_clips(row);
   expect(!clips.empty(),"No assigned clip");
   for(unsigned slot=0;slot<4;++slot){
    auto playback=roster_playback(builder.build(row,slot),catalog.load(clips.front()),builder);
    corners+=checkPlayback(std::move(playback),dir/"mesh.wcm");++costumes;
   }
  }
  auto jj=catalog.find("jj.cat",266);
  auto linked=catalog.linked_clips(jj.at(0));
  auto partner=std::find_if(linked.begin(),linked.end(),[](auto x){return x.id==267&&x.field==14;});
  expect(partner!=linked.end(),"No linked Stroke defense");
  auto pair=compare_roster_playback(roster_playback(builder.build(30,0),catalog.load(jj[0]),builder),
    roster_playback(builder.build(1,1,0,1),catalog.load(partner->index),builder));
  auto linkedCorners=checkPlayback(std::move(pair),dir/"mesh.wcm");
  std::cout<<costumes<<" costumes, "<<corners<<" native triangle corners, "<<costumes*3
           <<" pose samples; linked comparison "<<linkedCorners<<" corners / 3 samples passed\n";
  std::filesystem::remove_all(dir);return 0;
 }catch(const std::exception& e){std::filesystem::remove_all(dir);std::cerr<<e.what()<<"\n";return 1;}
}

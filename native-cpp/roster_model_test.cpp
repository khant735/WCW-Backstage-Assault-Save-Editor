#include "roster_model.hpp"
#include <iostream>
#include <set>
using namespace wcw;
static void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
static void synthetic(){
    auto names=roster_mesh_names({4,6,65536},1,true);
    check(names.body=="caw44.v3o"&&names.hair=="hair61.v3o","native names");
    bool rejected=false;try{roster_mesh_names({1,19,65536});}catch(const std::invalid_argument&){rejected=true;}check(rejected,"invalid hair");
    rejected=false;try{roster_mesh_names({1,0,65536},2,true);}catch(const std::invalid_argument&){rejected=true;}check(rejected,"unsupported alternate");
    std::vector<CompositedRegion> regions;
    for(unsigned i=0;i<std::size(regions_layout);++i){
        auto r=captured_caw_layout[i?i+1:0];
        regions.push_back({regions_layout[i].name,{r.width,r.height,std::vector<Pixel>(r.width*r.height,Pixel{uint8_t(i+1),0,0,255})},{}});
    }
    // Distinguish the two vertically stacked head halves.
    for(size_t i=64*48;i<64*96;++i)regions[0].image.pixels[i][0]=42;
    auto atlas=roster_atlas(regions);
    auto pixel=[&](unsigned x,unsigned y){return atlas.pixels[y*256+x][0];};
    check(atlas.width==256&&atlas.height==256,"atlas dimensions");
    check(pixel(0,16)==1&&pixel(64,16)==42&&pixel(128,16)==42&&pixel(192,16)==42,"head transfers");
    check(pixel(0,64)==2&&pixel(64,64)==3&&pixel(192,64)==4&&pixel(128,64)==11,"upper atlas");
    check(pixel(0,128)==10&&pixel(64,128)==9&&pixel(128,128)==6&&pixel(160,128)==8&&pixel(192,128)==5&&pixel(224,128)==7,"lower atlas");
    V3OModel body,hair;
    body.vertices={{{1,2,3},0},{{2,4,6},1},{{3,6,9},1},{{4,8,12},1}};
    hair.vertices={{{8,9,10},0},{{4,5,6},0},{{1,2,3},1}};
    V3OPacket p{};p.count=4;p.indices={0,1,2,3};p.tpage=0xba;p.clut=0x40e0;p.uv={{{0,0},{127,255},{50,50},{0,255}}};
    body.polygons.push_back(p);p.secondary=true;body.polygons.push_back(p);
    p.secondary=false;p.count=3;p.indices={0,1,2,0};p.tpage=0xbb;p.clut=0x40a0;hair.polygons.push_back(p);
    SkeletonTransforms bind{};for(auto& j:bind)j.rotation={{{4096,0,0},{0,4096,0},{0,0,4096}}};
    auto m=assemble_roster_model(body,hair,names,{4,6,65536},1,bind,atlas);
    check(m.mesh.vertices.size()==7&&m.mesh.faces.size()==3&&m.secondary_packets==1,"merge counts");
    check(m.mesh.faces[0].corners[1].vertex==3&&m.mesh.faces[2].corners[2].vertex==6,"group indexed remap");
    check(m.mesh.uv[m.mesh.faces[2].corners[1].uv][0]==255.5/256.,"page offset");
    auto payload=make_vulkan_mesh(m.mesh,{{"roster",m.atlas}});
    check(payload.atlas.image.width==256&&payload.atlas.image.height==256,"Vulkan atlas exact size");
    auto old=m.mesh.vertices;bind[0].translation={128,0,0};m.pose(bind);
    check(m.mesh.vertices[0][0]==old[0][0]+128&&m.mesh.vertices[3]==old[3],"pose group binding");
    m.ids.scale_multiplier_q16=32768;m.pose(bind);
    check(m.mesh.vertices[0][0]==(old[0][0]+128)/2,"tiny scale");
    std::cout<<"Synthetic native geometry, transfer, UV, pose and scale checks passed\n";
}
static void disc_test(const char* path){
    PSXDisc disc(path);RosterModelBuilder b(disc);unsigned count=0;
    // The archive contains exactly the valid selection combinations.
    for(unsigned body=1;body<=7;++body)for(unsigned hair=0;hair<=29;++hair){
        if(hair>=15&&hair<20)continue;
        for(unsigned slot=0;slot<3;++slot)for(bool alt:{false,true}){
            if(slot==2&&alt)continue;
            NativeAppearanceIds ids{uint8_t(body),uint8_t(hair),65536};
            auto names=roster_mesh_names(ids,slot,alt);
            auto m=assemble_roster_model(b.member(names.body),b.member(names.hair),names,ids,slot,b.bind,{256,256,std::vector<Pixel>(256*256)});
            check(m.primary_packets[0]>0&&m.primary_packets[1]>0,"native body and hair packets");
            ++count;
        }
    }
    check(count==875,"native combinations");
    std::cout<<count<<" native body/hair/slot combinations verified\n";
    unsigned good=0;
    for(unsigned w=0;w<64;++w)for(unsigned s=0;s<4;++s){
        auto m=b.build(w,s);auto payload=make_vulkan_mesh(m.mesh,{{"roster",m.atlas}});
        check(payload.atlas.image.width==256&&!payload.payload.empty(),"disc render payload");
        check(std::any_of(m.atlas.pixels.begin(),m.atlas.pixels.end(),[](auto p){return p[3]!=0;}),"empty texture atlas");
        if(w==0&&s==0){
            auto dir=std::filesystem::temp_directory_path()/"wcw-roster-model-test";
            if(std::filesystem::create_directory(dir)){
                try{auto obj=dir/"native.obj";export_roster_model(m,obj);auto parsed=load_obj(obj);
                    check(parsed.vertices.size()==m.mesh.vertices.size()&&parsed.faces.size()==m.mesh.faces.size(),"OBJ round trip");
                    std::ifstream img(dir/"native.png",std::ios::binary);std::array<uint8_t,24> bytes{};
                    img.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
                    check(img&&bytes[18]==1&&bytes[19]==0&&bytes[22]==1&&bytes[23]==0,"PNG 256x256");
                }catch(...){std::filesystem::remove_all(dir);throw;}std::filesystem::remove_all(dir);
            }
        }
        ++good;
    }
    check(good==256,"full roster");
    std::cout<<good<<" original costume geometry + atlas + Vulkan payload checks passed\n";
}
int main(int argc,char** argv){try{synthetic();if(argc>1)disc_test(argv[1]);return 0;}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}

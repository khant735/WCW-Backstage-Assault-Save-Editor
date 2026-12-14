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
    check(pixel(0,128)==10&&pixel(64,128)==9&&pixel(128,128)==5&&pixel(160,128)==7&&pixel(192,128)==6&&pixel(224,128)==8,"lower atlas and arm side routing");
    Image asym{4,1,{{1,2,3,255},{4,5,6,255},{7,8,9,0},{10,11,12,0}}};
    check(!roster_layer_mirrored(8,"kneep0",ColourSpec{36,7})&&roster_layer_mirrored(8,"kneep0",ColourSpec{37,7}),"kneepad mirror flag");
    check(roster_layer_mirrored(9,"tatle1",ColourSpec{35,3})&&!roster_layer_mirrored(9,"tatle1",ColourSpec{34,3}),"tattoo mirror flag");
    check(roster_layer_mirrored(3,"lgoch0",ColourSpec{18,16})&&!roster_layer_mirrored(2,"lgoch0",ColourSpec{18,16}),"rear logo mirror flag");
    mirror_roster_layer(asym);
    check(asym.pixels[0][0]==10&&asym.pixels[3][0]==1,"mirror preserves RGBA");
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
    // In bind space the companion is initialized to the same world point.
    // At runtime a 64/128 source weight moves the source halfway toward
    // the companion's separately transformed point.
    std::vector<V3OVertex> linked={{{20,4,6},0},{{0,0,0},1}};
    std::vector<RosterVertexLink> links={{0,1,64}};
    SkeletonTransforms rest{};
    for(auto& j:rest)j.rotation={{{4096,0,0},{0,4096,0},{0,0,4096}}};
    rest[1].translation={10,0,0};
    initialize_roster_links(linked,links,rest);
    check(linked[1].local==std::array<int16_t,3>{10,4,6},"companion bind localization");
    auto verts=roster_pose_vertices(linked,{1,0,65536},rest,links);
    check(verts[0]==verts[1],"bind seam");
    rest[1].translation[0]+=100;
    verts=roster_pose_vertices(linked,{1,0,65536},rest,links);
    check(verts[0][0]==70&&verts[1][0]==120,"runtime weighted seam");
    links[0].weight=128;
    check(roster_pose_vertices(linked,{1,0,65536},rest,links)[0][0]==20,"full source weight");
    std::cout<<"Synthetic native geometry, transfer, UV, pose and scale checks passed\n";
}
static void disc_test(const char* path){
    PSXDisc disc(path);RosterModelBuilder b(disc);unsigned count=0;
    unsigned meshes_with_links=0,duplicate_triangles=0,total_links=0;
    for(unsigned body=1;body<=7;++body)for(unsigned variant=0;variant<5;++variant){
        auto& mesh=b.member("caw"+std::to_string(body)+std::to_string(variant)+".v3o");
        std::set<std::array<uint16_t,3>> primary;
        auto tri=[](auto& p,unsigned a,unsigned b,unsigned c){std::array<uint16_t,3> t{p.indices[a],p.indices[b],p.indices[c]};std::sort(t.begin(),t.end());return t;};
        for(auto& p:mesh.polygons)if(!p.secondary){primary.insert(tri(p,0,1,2));if(p.count==4)primary.insert(tri(p,2,1,3));}
        unsigned found=0;
        for(auto& p:mesh.polygons)if(p.secondary){check(primary.contains(tri(p,0,1,2)),"secondary not in primary topology");++found;}
        check(found==185&&!mesh.links.empty(),"native link and duplicate counts");
        ++meshes_with_links;duplicate_triangles+=found;total_links+=unsigned(mesh.links.size());
    }
    check(meshes_with_links==35&&duplicate_triangles==6475&&total_links==1925,"native weld inventory");
    std::cout<<meshes_with_links<<" linked body models; "<<total_links<<" vertex pairs; "<<duplicate_triangles<<" duplicate secondary triangles verified\n";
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
    RosterResources resources(disc);
    unsigned good=0,shared=0,scalps=0,bangs=0;
    // Check actual geometry coverage and the source texture selected by each
    // costume, not just whether the Vulkan payload is nonempty.
    for(unsigned w=0;w<64;++w)for(unsigned s=0;s<4;++s){
        auto c=resources.costume(w,s);auto ids=c.appearance_ids();
        auto m=b.build(w,s);
        if(c.preset[39]&&c.preset[39]!=255){
            auto fringe=std::find_if(c.textures.begin(),c.textures.end(),[](const auto& r){return r.name.starts_with("bangs0");});
            check(fringe!=c.textures.end(),"selected bangs missing");
            if(w==51&&s==0)check(fringe->name=="bangs006.pup","Scott Hall selected fringe");
            ++bangs;
        }
        auto hair=std::find_if(c.textures.begin(),c.textures.end(),[](const auto& r){return r.name.starts_with("hair_0");});
        if(ids.hair!=0&&ids.hair!=20){
            check(hair!=c.textures.end(),"non-bald costume missing shared hair");
            check(std::any_of(m.atlas.pixels.begin()+64*256,m.atlas.pixels.begin()+128*256,[](Pixel p){return p[3]!=0;}),"empty hair atlas region");
            unsigned opaque=0,covered=0;
            for(unsigned y=64;y<128;++y)for(unsigned x=0;x<64;++x)opaque+=m.atlas.pixels[y*256+x][3]!=0;
            for(auto& f:m.mesh.faces)if(f.group=="hair")for(auto k:f.corners){
                auto uv=m.mesh.uv.at(k.uv);unsigned x=unsigned(uv[0]*256),y=unsigned((1.-uv[1])*256);
                if(x<64&&y>=64&&y<128)covered+=m.atlas.pixels[y*256+x][3]!=0;
            }
            check(opaque>0&&covered>0,"shared hair not sampled by actual hair geometry");
            if(w==51&&s==0)check(hair->name=="hair_006.pup"&&m.names.hair=="hair130.v3o","Scott Hall selected shared hair");
            ++shared;
        }else{
            check(hair==c.textures.end(),"bald/scalp model has invented shared hair");
            for(auto& f:m.mesh.faces)if(f.group=="hair")for(auto k:f.corners){
                auto uv=m.mesh.uv.at(k.uv);unsigned x=unsigned(uv[0]*256),y=unsigned((1.-uv[1])*256);
                check(m.atlas.pixels.at(y*256+x)[3]!=0,"scalp vertex samples transparent atlas");
            }
            ++scalps;
        }
        if((w==28||w==51)&&s==0){
            check(c.preset[36]&&c.preset[37],"both knee selectors populated");
            auto it=std::find_if(c.textures.begin(),c.textures.end(),[](const auto& r){return r.name.starts_with("kneep0");});
            check(it!=c.textures.end(),"missing kneepad source");
            auto raw=RosterResources::decoded(it->data);
            for(unsigned side=0;side<2;++side){
                auto palette=masked_palette(raw,colour_parameters(c.preset,36+side),7);
                auto knee=render_pup(raw,palette,true,!palette.empty());
                if(side)mirror_roster_layer(knee);
                unsigned checked=0;
                for(unsigned y=0;y<128;++y)for(unsigned x=0;x<64;++x){
                    auto pixel=knee.pixels[y*64+x];
                    if(pixel[3]){
                        check(m.atlas.pixels[(128+y)*256+64+x]==pixel,"paired kneepad texel mismatch");
                        ++checked;
                    }
                }
                check(checked>0,"empty kneepad layer");
            }
        }
        auto payload=make_vulkan_mesh(m.mesh,{{"roster",m.atlas}});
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
    std::cout<<good<<" original costume geometry + atlas + Vulkan payload checks passed; "<<shared<<" shared hair and "<<scalps<<" scalp and "<<bangs<<" fringe selections verified\n";
}
int main(int argc,char** argv){try{synthetic();if(argc>1)disc_test(argv[1]);return 0;}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}

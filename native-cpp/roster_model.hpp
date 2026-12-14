#pragma once
#include "roster_composite.hpp"
#include "pup_upload_layout.hpp"
#include "mesh_atlas.hpp"
#include "png_core.hpp"
#include "../native/vulkan/animation/wcw_v3o.hpp"
#include "../native/vulkan/animation/wcw_cat_transform.hpp"
#include <locale>

namespace wcw {
struct RosterMeshNames {std::string body,hair;};
// SLUS_012.74 8001A754: body uses slot+3 when global bit 2 is set;
// hair uses the unmodified runtime slot. Slot here is not costume slot.
inline RosterMeshNames roster_mesh_names(NativeAppearanceIds ids,unsigned slot=0,bool alternate=false){
    if(ids.body<1||ids.body>7||!(ids.hair<=14||(ids.hair>=20&&ids.hair<=29))
       ||slot>2||(alternate&&slot>1))throw std::invalid_argument("Unsupported native model selector");
    return {"caw"+std::to_string(ids.body)+std::to_string(slot+(alternate?3:0))+".v3o",
            "hair"+std::to_string(ids.hair)+std::to_string(slot)+".v3o"};
}
inline TrigTable roster_trig(std::span<const uint8_t> exe){
    if(exe.size()<0x7B7A0+16384||std::string(exe.begin(),exe.begin()+8)!="PS-X EXE")
        throw std::runtime_error("Unsupported USA executable");
    TrigTable trig{};
    for(size_t i=0;i<trig.size();++i)for(unsigned k=0;k<2;++k){
        unsigned p=0x7B7A0+4*i+2*k;unsigned v=exe[p]|unsigned(exe[p+1])<<8;
        trig[i][k]=static_cast<int16_t>(v>=32768?int(v)-65536:int(v));
        if(trig[i][k]<-4096||trig[i][k]>4096)throw std::runtime_error("Invalid original trig table");
    }
    if(trig[0]!=std::array<int16_t,2>{0,4096}||trig[1024]!=std::array<int16_t,2>{4096,0}||trig[2048]!=std::array<int16_t,2>{0,-4096}||trig[3072]!=std::array<int16_t,2>{-4096,0})throw std::runtime_error("Unsupported original trig table");
    return trig;
}
// RGBA reconstruction from original layers using the recorded CAW transfer
// rectangles. This does not reproduce the game's shared indexed CLUT pipeline.
inline Image roster_atlas(const std::vector<CompositedRegion>& regions){
    Image atlas{256,256,std::vector<Pixel>(256*256)};
    for(unsigned r=0;r<captured_caw_layout.size();++r){
        const auto& layout=captured_caw_layout[r];
        // The costume archive orders the two arm sides opposite the
        // V3O atlas columns (Goldberg asymmetric tattoo reference).
        // Swap both side pairs together; do not mirror the entire body.
        unsigned source=r<2?0:r-1;
        if(r>=5&&r<=8)source=4+((r-5)^1u);
        auto name=regions_layout[source].name;
        auto it=std::find_if(regions.begin(),regions.end(),[&](const auto& x){return x.name==name;});
        if(it==regions.end()){if(r==2)continue;throw std::runtime_error("Missing roster texture region");}
        const auto& im=it->image;
        if(im.width!=layout.width||im.height!=layout.height||im.pixels.size()!=size_t(im.width)*im.height)
            throw std::runtime_error("Roster texture dimensions");
        for(auto t:pup_upload_transfers(r,layout)){
            unsigned x=(t.x-896)*2,y=t.y-256,w=t.wordWidth*2;
            if(x+w>256||y+t.height>256||t.byteOffset+size_t(w)*t.height>im.pixels.size())
                throw std::runtime_error("Roster atlas transfer bounds");
            for(unsigned j=0;j<t.height;++j)
                std::copy_n(im.pixels.begin()+t.byteOffset+size_t(j)*w,w,atlas.pixels.begin()+size_t(y+j)*256+x);
        }
    }
    return atlas;
}
struct RosterVertexLink {size_t source,companion;uint32_t weight;};
// The loader (8001AA08) writes the companion local vertex in its own
// coordinate frame so it meets the source in bind pose. Use the current
// candidate bind matrices and the original Q12 integer rotation arithmetic.
inline void initialize_roster_links(std::vector<V3OVertex>& local,
    const std::vector<RosterVertexLink>& links,const SkeletonTransforms& bind){
    for(auto link:links){
        auto& source=local.at(link.source);auto& companion=local.at(link.companion);
        auto p=transformVertex(bind.at(source.group),{source.local[0],source.local[1],source.local[2]});
        const auto& target=bind.at(companion.group);
        for(unsigned i=0;i<3;++i){
            int64_t sum=0;for(unsigned j=0;j<3;++j)sum+=int64_t(target.rotation[j][i])*(p[j]-target.translation[j]);
            companion.local[i]=int16_t(std::clamp<int32_t>(floorQ12(sum),-32768,32767));
        }
    }
}
inline std::vector<std::array<double,3>> roster_pose_vertices(const std::vector<V3OVertex>& local,
    NativeAppearanceIds ids,const SkeletonTransforms& transforms,const std::vector<RosterVertexLink>& links={}){
    std::vector<std::array<double,3>> vertices;vertices.reserve(local.size());
    const double scale=ids.scale_multiplier_q16/65536.0;
    for(const auto& v:local){
        auto p=transformVertex(transforms.at(v.group),{v.local[0],v.local[1],v.local[2]});
        vertices.push_back({p[0]*scale,p[1]*scale,p[2]*scale});
    }
    // The PS1 blends projected screen X/Y (80044D70). Vulkan uses an
    // orthographic 3D camera, so interpolate world points with the same
    // weights. This deliberately does not claim pixel-identical GTE depth.
    for(auto link:links){
        auto& a=vertices.at(link.source);auto& b=vertices.at(link.companion);
        for(unsigned i=0;i<3;++i)a[i]+=(b[i]-a[i])*double(128-link.weight)/128.;
    }
    return vertices;
}
struct RosterModel {
    RosterMeshNames names;
    NativeAppearanceIds ids{};
    std::vector<V3OVertex> local;
    std::vector<RosterVertexLink> links;
    Mesh mesh;
    Image atlas;
    size_t secondary_packets{};
    size_t hair_edge_uv_repairs{};
    std::array<size_t,2> primary_packets{};
    void pose(const SkeletonTransforms& transforms){
        mesh.vertices=roster_pose_vertices(local,ids,transforms,links);
    }
};
// Preview sampling correction: the separate 64x64 hair tile occupies
// atlas x=0..63, y=64..127. Some original V3O triangles on the *interior*
// of a hair shell have all three V coordinates on its last row. Green
// cutout texels on that row then stretch across an entire polygon, rather
// than remaining small feathered fringe pixels. Use the nearest wholly
// opaque interior row over that triangle's U interval. Keep original mesh,
// atlas, U coordinates, and open-edge / noncollapsed fringe UVs intact.
// This is a preview correction, not a claim of original PS1 UV adjustment.
inline size_t repair_roster_hair_edge_uvs(Mesh& mesh,const Image& atlas){
    if(atlas.width!=256||atlas.height!=256||atlas.pixels.size()!=256*256)return 0;
    using Edge=std::pair<size_t,size_t>;
    std::map<Edge,unsigned> edges;
    for(const auto& f:mesh.faces)if(f.group=="hair"&&f.corners.size()==3)
        for(unsigned k=0;k<3;++k)
            ++edges[std::minmax(f.corners[k].vertex,f.corners[(k+1)%3].vertex)];
    size_t changed=0;
    for(auto& f:mesh.faces){
        if(f.group!="hair"||f.corners.size()!=3)continue;
        bool interior=true;int lo=64,hi=-1;
        for(unsigned k=0;k<3;++k){
            if(edges.at(std::minmax(f.corners[k].vertex,f.corners[(k+1)%3].vertex))!=2)
                interior=false;
            const auto uv=mesh.uv.at(f.corners[k].uv);
            const auto x=int(uv[0]*256),y=int((1.-uv[1])*256);
            if(x<0||x>=64||y!=127)interior=false;
            lo=std::min(lo,x);hi=std::max(hi,x);
        }
        if(!interior)continue;
        auto opaque=[&](int y){
            for(int x=lo;x<=hi;++x)if(!atlas.pixels[y*256+x][3])return false;
            return true;
        };
        if(opaque(127))continue;
        // Never jump beyond the measured edge band of the original hair
        // tiles (max 8 texels); leave unknown/empty tiles unchanged.
        for(int y=126;y>=119;--y)if(opaque(y)){
            for(auto& c:f.corners){
                // Keep the remap face-local even for callers sharing UVs.
                auto uv=mesh.uv.at(c.uv);uv[1]=1.-(y+.5)/256.;
                c.uv=static_cast<long long>(mesh.uv.size());
                mesh.uv.push_back(uv);
            }
            ++changed;break;
        }
    }
    return changed;
}
// SLUS 80019FE8 merges body and hair vertices within each of 26 groups.
// Primary packet connectivity is retained. The raw-index secondary triangles
// duplicate primary topology in the USA roster assets and are not drawn twice.
// Link companions are rebased alongside their source vertices.
inline RosterModel assemble_roster_model(const V3OModel& body,const V3OModel& hair,
    RosterMeshNames names,NativeAppearanceIds ids,unsigned slot,const SkeletonTransforms& bind,Image atlas){
    RosterModel out;out.names=std::move(names);out.ids=ids;out.atlas=std::move(atlas);
    if(slot>2)throw std::invalid_argument("Invalid runtime roster slot");
    const V3OModel* models[]={&body,&hair};
    std::array<std::vector<size_t>,2> remap{std::vector<size_t>(body.vertices.size()),std::vector<size_t>(hair.vertices.size())};
    for(unsigned g=0;g<26;++g)for(unsigned m=0;m<2;++m)for(size_t i=0;i<models[m]->vertices.size();++i){
        auto v=models[m]->vertices[i];if(v.group>=26)throw std::runtime_error("Invalid V3O group");
        if(v.group==g){remap[m][i]=out.local.size();out.local.push_back(v);}
    }
    for(unsigned m=0;m<2;++m)for(auto l:models[m]->links)
        out.links.push_back({remap[m].at(l.source),remap[m].at(l.companion),l.weight});
    initialize_roster_links(out.local,out.links,bind);
    out.pose(bind);
    for(unsigned m=0;m<2;++m)for(const auto& p:models[m]->polygons){
        if(p.secondary){++out.secondary_packets;continue;}
        unsigned base=0xb8+2*slot;
        if((p.tpage!=base&&p.tpage!=base+1)||(p.clut!=0x4020+0x80*slot&&p.clut!=0x4060+0x80*slot))
            throw std::runtime_error("Unsupported roster texture page/CLUT");
        unsigned offset=128*(p.tpage-base);
        auto triangle=[&](unsigned a,unsigned b,unsigned c){
            MeshFace f{{},m?"hair":"body","roster"};
            for(auto i:{a,b,c}){
                unsigned x=offset+p.uv[i][0];if(x>=256)throw std::runtime_error("Roster UV outside atlas");
                size_t uv=out.mesh.uv.size();
                out.mesh.uv.push_back({(x+.5)/256.,1.-(p.uv[i][1]+.5)/256.});
                f.corners.push_back({remap[m].at(p.indices[i]),static_cast<long long>(uv)});
            }out.mesh.faces.push_back(std::move(f));
        };
        if(p.count!=3&&p.count!=4)throw std::runtime_error("Invalid roster packet");
        ++out.primary_packets[m];triangle(0,1,2);if(p.count==4)triangle(2,1,3);
    }
    if(out.mesh.faces.empty())throw std::runtime_error("Empty roster geometry");
    out.hair_edge_uv_repairs=repair_roster_hair_edge_uvs(out.mesh,out.atlas);
    return out;
}
class RosterModelBuilder {
    RosterResources resources;
    std::map<std::string,V3OModel> models;
public:
    TrigTable trig{};
    PoseRotations base{};
    SkeletonTransforms bind{};
    explicit RosterModelBuilder(const PSXDisc& disc):resources(disc){
        trig=roster_trig(resources.archive("SLUS_012.74"));
        base=originalBaseRotations(trig);bind=staticBindTransforms(base,{base[26],{0,0,0}});
        for(auto& a: RosterResources::members(resources.archive("MOD3D.BIG"),"MOD3D.BIG")){
            if(!a.name.ends_with(".v3o")||!(a.name.starts_with("caw")||a.name.starts_with("hair")))continue;
            if(!models.emplace(a.name,decodeV3O(RosterResources::decoded(a.data))).second)
                throw std::runtime_error("Duplicate native roster mesh: "+a.name);
        }
    }
    const V3OModel& member(const std::string& name)const{return models.at(name);}
    RosterModel build(unsigned wrestler,unsigned costume,std::uint32_t flags=0,unsigned slot=0,bool alternate=false){
        auto c=resources.costume(wrestler,costume);auto ids=c.appearance_ids(flags);
        auto names=roster_mesh_names(ids,slot,alternate);
        auto atlas=roster_atlas(composite_costume(c,resources.skin(c.preset),resources.archive("FLUFF.OVR")));
        return assemble_roster_model(member(names.body),member(names.hair),names,ids,slot,bind,std::move(atlas));
    }
    void sample(RosterModel& model,const CatNative& cat,uint32_t tick)const{
        model.pose(sampleTransforms(cat,tick,base,{base[26],{0,0,0}},trig,originalOffsets));
    }
};
// Export a complete candidate model (primary body and hair groups), with
// an exact 256x256 image. Refuse overwrites of any of the three files.
inline void export_roster_model(const RosterModel& model,const std::filesystem::path& obj){
    auto mtl=obj;mtl.replace_extension(".mtl");
    auto png=obj;png.replace_extension(".png");
    if(obj.extension()!=".obj"||std::filesystem::exists(obj)||std::filesystem::exists(mtl)||std::filesystem::exists(png))
        throw std::runtime_error("Choose a new .obj filename (OBJ/MTL/PNG must not exist)");
    auto filename=[](const std::filesystem::path& p){auto s=p.filename().u8string();return std::string(s.begin(),s.end());};
    std::ostringstream o,m;o.imbue(std::locale::classic());o<<std::setprecision(12);
    o<<"# Native primary geometry: "<<model.names.body<<" + "<<model.names.hair<<"\n# RGBA candidate; duplicate secondary packets omitted, joint links blended\nmtllib "<<filename(mtl)<<"\n";
    for(auto v:model.mesh.vertices)o<<"v "<<v[0]<<" "<<v[1]<<" "<<v[2]<<"\n";
    for(auto uv:model.mesh.uv)o<<"vt "<<uv[0]<<" "<<uv[1]<<"\n";
    std::string group;for(auto& f:model.mesh.faces){
        if(group!=f.group){group=f.group;o<<"g "<<group<<"\nusemtl roster\n";}
        o<<"f";for(auto c:f.corners)o<<" "<<c.vertex+1<<"/"<<c.uv+1;o<<"\n";
    }
    m<<"newmtl roster\nKd 1 1 1\nmap_Kd "<<filename(png)<<"\n";
    auto bytes=encode_png(model.atlas);
    auto write=[](const auto& p,const char* data,size_t n){std::ofstream f(p,std::ios::binary);f.write(data,static_cast<std::streamsize>(n));if(!f)throw std::runtime_error("Roster export write failed");};
    auto a=o.str(),b=m.str();write(obj,a.data(),a.size());write(mtl,b.data(),b.size());write(png,reinterpret_cast<const char*>(bytes.data()),bytes.size());
}
}

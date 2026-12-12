#pragma once
#include "mesh_triangles.hpp"
#include "texture_core.hpp"
#include <bit>
#include <limits>
namespace wcw {
struct AtlasSlot {unsigned x,y,w,h;};
struct MeshAtlas {Image image;std::map<std::string,AtlasSlot> slots;};
inline MeshAtlas pack_mesh_atlas(const std::map<std::string,Image>& textures){
    if(textures.empty())throw std::runtime_error("Empty atlas");
    // The roster atlas already covers a complete PS1 256x256 allocation.
    // A single clamped texture needs no inter-tile gutter.
    if(textures.size()==1&&textures.contains("roster")){
        const auto& t=textures.at("roster");
        if(t.width==256&&t.height==256&&t.pixels.size()==256*256)
            return {t,{{"roster",{0,0,256,256}}}};
    }
    std::vector<std::string> keys;
    for(auto& [k,t]:textures){if(!t.width||!t.height||t.width>8190||t.height>8190||t.pixels.size()!=size_t(t.width)*t.height)throw std::runtime_error("Invalid atlas texture");keys.push_back(k);}
    std::stable_sort(keys.begin(),keys.end(),[&](auto& a,auto& b){auto& x=textures.at(a);auto& y=textures.at(b);return std::pair{x.height,x.width}>std::pair{y.height,y.width};});
    for(unsigned side:{256u,512u,1024u,2048u,4096u,8192u}){
        unsigned x=0,y=0,row=0;std::map<std::string,AtlasSlot> slots;bool ok=true;
        for(auto& k:keys){auto& t=textures.at(k);unsigned w=t.width+2,h=t.height+2;if(w>side||h>side){ok=false;break;}if(x+w>side){x=0;y+=row;row=0;}if(y+h>side){ok=false;break;}slots[k]={x+1,y+1,t.width,t.height};x+=w;row=std::max(row,h);}
        if(!ok)continue;
        Image im{side,side,std::vector<Pixel>(size_t(side)*side,Pixel{0,0,0,0})};
        for(auto& [k,s]:slots){auto& t=textures.at(k);for(unsigned dy=0;dy<s.h+2;++dy)for(unsigned dx=0;dx<s.w+2;++dx){auto sx=std::clamp(dx,1u,s.w)-1,sy=std::clamp(dy,1u,s.h)-1;im.pixels[size_t(s.y-1+dy)*side+s.x-1+dx]=t.pixels[size_t(sy)*s.w+sx];}}
        return {std::move(im),std::move(slots)};
    }throw std::runtime_error("Textures exceed Vulkan atlas capacity");
}
inline void mesh_u32(Bytes& b,std::uint32_t v){for(int i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
inline void mesh_float(Bytes& b,double v){float f=static_cast<float>(v);if(!std::isfinite(f))throw std::runtime_error("Nonfinite mesh coordinate");mesh_u32(b,std::bit_cast<std::uint32_t>(f));}
struct VulkanMesh {Bytes payload;MeshAtlas atlas;};
inline VulkanMesh make_vulkan_mesh(const Mesh& m,const std::map<std::string,Image>& materials,bool repeat=false){
    auto triangles=triangulate(m);if(triangles.empty())throw std::runtime_error("Empty mesh");
    std::map<std::string,Image> used;
    for(auto& tri:triangles){auto& k=m.faces.at(tri.face).material;if(used.contains(k))continue;auto it=materials.find(k);if(it==materials.end())used.emplace(k,Image{1,1,{{133,151,168,255}}});else{for(auto p:it->second.pixels)if(p[3]!=0&&p[3]!=255)throw std::runtime_error("Partial transparency requires CPU renderer");used.emplace(k,it->second);}}
    auto atlas=pack_mesh_atlas(used);Bytes b{'W','C','M','2'};mesh_u32(b,static_cast<std::uint32_t>(triangles.size()));
    for(auto& tri:triangles){auto& k=m.faces.at(tri.face).material;auto s=atlas.slots.at(k);double side=atlas.image.width;mesh_u32(b,3);
        for(auto c:tri.corners){for(auto v:m.vertices.at(c.vertex))mesh_float(b,v);double u=.5,v=.5;if(materials.contains(k)){if(c.uv<0||size_t(c.uv)>=m.uv.size())throw std::runtime_error("Textured corner lacks UV");u=m.uv[c.uv][0];v=m.uv[c.uv][1];}
            mesh_float(b,u);mesh_float(b,1-v);b.insert(b.end(),{128,128,128,255});mesh_u32(b,0);mesh_float(b,s.x/side);mesh_float(b,s.y/side);mesh_float(b,s.w/side);mesh_float(b,s.h/side);mesh_u32(b,repeat?2:1);
        }
    }return {std::move(b),std::move(atlas)};
}
}

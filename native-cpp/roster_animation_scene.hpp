#pragma once
#include "roster_model.hpp"
#include "roster_cat_archive.hpp"
#include <functional>
#include <memory>
#include "../native/vulkan/animation/wcw_cat_root.hpp"
namespace wcw {
using RosterVertices=std::vector<std::array<double,3>>;
struct RosterBounds {
    std::array<double,3> lo{},hi{};
    bool empty=true;
    void include(const RosterVertices& vertices){
        for(auto& v:vertices){
            if(empty){lo=hi=v;empty=false;}
            for(unsigned i=0;i<3;++i){lo[i]=std::min(lo[i],v[i]);hi[i]=std::max(hi[i],v[i]);}
        }
    }
    void include(const RosterBounds& b){
        if(!b.empty)include(RosterVertices{b.lo,b.hi});
    }
};
struct RosterPlayback {
    Mesh mesh;
    std::map<std::string,Image> textures;
    std::function<RosterVertices(uint32_t)> pose;
    std::function<std::vector<std::optional<CatRootPosition>>(uint32_t)> root_positions;
    uint32_t ticks{};
    RosterBounds bounds;
};
// Decode every frame once before playback. Keep a fixed animation envelope so
// the camera near/far mapping and initial scale do not change with each pose.
inline RosterPlayback roster_playback(RosterModel model,CatNative cat,const RosterModelBuilder& builder){
    RosterPlayback out;
    out.ticks=cat.duration()*2184u;
    auto clip=std::make_shared<const CatNative>(std::move(cat));
    if(!out.ticks)throw std::runtime_error("Empty CAT duration");
    auto root_channels=cat_root_channels(*clip);
    // Preflight the bounded root stream in authored clip space. A truncated
    // sample holds the last valid position; the diagnostic still reports it
    // as unavailable. Seeking and looping produce the same pose.
    struct RootFrame {std::optional<CatRootPosition> source;CatRootPosition applied{};};
    auto roots=std::make_shared<std::vector<RootFrame>>();
    roots->reserve(clip->duration());
    CatRootPosition previous{};
    for(uint32_t t=0;t<out.ticks;t+=2184){
        std::optional<CatRootPosition> source;
        try{source=sample_cat_root(*clip,root_channels,t);previous=*source;}
        catch(const std::runtime_error&){}
        roots->push_back({source,previous});
    }
    out.root_positions=[roots](uint32_t tick){
        return std::vector<std::optional<CatRootPosition>>{roots->at(std::min<size_t>(tick/2184,roots->size()-1)).source};
    };
    auto pose=[clip,roots,trig=builder.trig,base=builder.base,
        local=std::move(model.local),links=std::move(model.links),ids=model.ids,ticks=out.ticks](uint32_t tick){
        tick=std::min((tick/2184)*2184,ticks-2184);
        auto transforms=sampleTransforms(*clip,tick,base,{base[26],{0,0,0}},trig,originalOffsets);
        auto vertices=roster_pose_vertices(local,ids,transforms,links);
        const auto& root=roots->at(tick/2184).applied;
        for(auto& vertex:vertices)for(unsigned axis=0;axis<3;++axis)vertex[axis]+=root[axis];
        return vertices;
    };
    for(uint32_t t=0;t<out.ticks;t+=2184)out.bounds.include(pose(t));
    out.mesh=std::move(model.mesh);out.mesh.vertices=pose(0);
    out.textures.emplace("roster",std::move(model.atlas));out.pose=std::move(pose);
    return out;
}
// Linked CAT records share their authored coordinate space and clock.
// Do not inject model-envelope offsets: the root tracks carry separation.
// Runtime event/state dispatch and contact constraints are not emulated.
// The shorter clip holds its last frame.
inline RosterPlayback compare_roster_playback(RosterPlayback a,RosterPlayback b){
    if(a.bounds.empty||b.bounds.empty||!a.pose||!b.pose||!a.ticks||!b.ticks)
        throw std::runtime_error("Invalid linked playback");
    RosterPlayback out;
    out.mesh=std::move(a.mesh);
    auto nv=out.mesh.vertices.size(),nu=out.mesh.uv.size(),nn=out.mesh.normals.size();
    out.mesh.vertices.insert(out.mesh.vertices.end(),b.mesh.vertices.begin(),b.mesh.vertices.end());
    out.mesh.uv.insert(out.mesh.uv.end(),b.mesh.uv.begin(),b.mesh.uv.end());
    out.mesh.normals.insert(out.mesh.normals.end(),b.mesh.normals.begin(),b.mesh.normals.end());
    for(auto f:b.mesh.faces){
        for(auto& c:f.corners){c.vertex+=nv;if(c.uv>=0)c.uv+=static_cast<long long>(nu);if(c.normal>=0)c.normal+=static_cast<long long>(nn);}
        f.group="linked "+f.group;f.material="linked_roster";out.mesh.faces.push_back(std::move(f));
    }
    out.textures=std::move(a.textures);out.textures.emplace("linked_roster",std::move(b.textures.at("roster")));
    out.bounds=a.bounds;out.bounds.include(b.bounds);
    out.ticks=std::max(a.ticks,b.ticks);
    out.root_positions=[ra=std::move(a.root_positions),rb=std::move(b.root_positions)](uint32_t tick){
        std::vector<std::optional<CatRootPosition>> out;
        if(ra)out=ra(tick);
        if(rb){auto x=rb(tick);out.insert(out.end(),x.begin(),x.end());}
        return out;
    };
    out.pose=[pa=std::move(a.pose),pb=std::move(b.pose),ta=a.ticks,tb=b.ticks](uint32_t tick){
        auto va=pa(std::min(tick,ta-2184)),vb=pb(std::min(tick,tb-2184));
        va.insert(va.end(),vb.begin(),vb.end());return va;
    };
    return out;
}
}

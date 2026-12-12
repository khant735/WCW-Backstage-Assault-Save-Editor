#pragma once
#include "resource_core.hpp"
#include "texture_core.hpp"
namespace wcw {
struct ResourceNode {
    std::string name,method,error;
    Bytes original;
    bool provisional=false;
    std::size_t shpp_offset=0,shpp_index=0;
    std::vector<ResourceNode> children;
};
struct TraversalBudget {
    std::size_t bytes=256u*1024u*1024u,nodes=100000;
    unsigned max_depth=32;
};
inline ResourceNode resource_tree(std::string name,std::span<const std::uint8_t> b,TraversalBudget& budget,unsigned depth=0) {
    if(depth>budget.max_depth||!budget.nodes||b.size()>budget.bytes)throw std::runtime_error("Resource traversal limit");
    --budget.nodes;budget.bytes-=b.size();
    ResourceNode node;node.name=std::move(name);node.original.assign(b.begin(),b.end());
    auto child=[&](std::string n,std::span<const std::uint8_t> bytes){node.children.push_back(resource_tree(std::move(n),bytes,budget,depth+1));};
    auto le=[&](std::size_t p,unsigned n){if(p>b.size()||n>b.size()-p)throw std::runtime_error("Truncated field");std::size_t v=0;for(unsigned i=0;i<n;++i)v|=std::size_t(b[p+i])<<(8*i);return v;};
    auto tag=[&](std::size_t p,const char* s){return p<=b.size()&&b.size()-p>=4&&std::equal(s,s+4,b.begin()+p);};
    try {
        if(tag(0,"BIGF")||tag(0,"BIG4")||(b.size()>=2&&b[0]==0xc0&&b[1]==0xfb)){
            node.method="BIG";
            for(const auto& e:big_entries(b,true))child(e.name,b.subspan(e.offset,e.size));
        } else if(b.size()>=0x550&&b[0]<=3&&tag(0x310,"SHPP")&&le(0x334,2)&&le(0x336,2)&&0x350+le(0x334,2)*le(0x336,2)+512==b.size()&&std::all_of(b.begin()+16,b.begin()+16+b[0]*256,[](auto v){return v==0||v==255;})){
            node.method="PUP";child("pup_header.bin",b.first(16));
            for(unsigned i=0;i<b[0];++i)child("mask_"+std::to_string(i)+".bin",b.subspan(16+i*256,256));
            child("embedded.psh",b.subspan(0x310));
        } else if(tag(0,"SHPP")){
            node.method="SHPP";
            auto offsets=shpp_offsets(b);
            // The directory describes bounded texture records, never nested archives.
            for(std::size_t i=0;i+1<offsets.size();++i){
                auto record=b.subspan(offsets[i],offsets[i+1]-offsets[i]);
                if(depth>=budget.max_depth||!budget.nodes||record.size()>budget.bytes)
                    throw std::runtime_error("Resource traversal limit");
                --budget.nodes;
                budget.bytes-=record.size();
                ResourceNode entry;
                auto p=16+i*8;
                entry.name.assign(b.begin()+p,b.begin()+p+4);
                while(!entry.name.empty()&&entry.name.back()==0)entry.name.pop_back();
                entry.original.assign(record.begin(),record.end());
                entry.shpp_offset=offsets[i];
                entry.shpp_index=i;
                try{
                    auto t=shpp_texture(record);
                    entry.method="SHPP "+std::to_string(t.bpp)+"bpp"+(t.colors?" indexed":" direct")+
                                 (t.mode&128?" RefPack":" raw");
                }catch(const std::runtime_error& e){
                    entry.method="Unclassified SHPP record";
                    entry.error=e.what();
                }
                node.children.push_back(std::move(entry));
            }
        } else if(auto decoded=candidate_decode(b)){
            node.method=decoded->method;node.provisional=decoded->provisional;child("decoded.bin",decoded->bytes);
        }
    }catch(const std::runtime_error& e){node.error=e.what();}
    return node;
}
}

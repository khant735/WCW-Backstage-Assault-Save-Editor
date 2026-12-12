#pragma once
#include "roster_resources.hpp"
#include "../native/vulkan/animation/wcw_cat_native.hpp"
namespace wcw {
struct RosterCatRecord {unsigned ordinal;uint32_t id;size_t offset,bytes,clip_bytes;};
// DATA.BIG/*.cat: count, count relative 32-bit offsets, then records
// {move ID, payload length, payload}. A native 5/6 clip's internal data
// length excludes trailing event/metadata bytes. Preserve that boundary.
inline std::vector<RosterCatRecord> roster_cat_records(std::span<const uint8_t> b){
    auto u32=[&](size_t p){return uint32_t(tex_le(b,p,4));};
    auto n=u32(0);
    if(!n||n>100000||4ull+4ull*n>b.size())throw std::runtime_error("CAT collection header");
    size_t base=4+4ull*n;std::vector<RosterCatRecord> out;out.reserve(n);
    if(u32(4)!=0)throw std::runtime_error("CAT collection first offset");
    for(unsigned i=0;i<n;++i){
        uint64_t start=uint64_t(base)+u32(4+4ull*i);
        uint64_t end=i+1<n?uint64_t(base)+u32(8+4ull*i):b.size();
        if(start>end||end>b.size()||end-start<8)throw std::runtime_error("CAT record bounds");
        auto id=u32(size_t(start)),size=u32(size_t(start)+4);
        if(size>end-start-8)throw std::runtime_error("CAT record size");
        size_t offset=size_t(start)+8,clip=0;
        if(size>=8&&(b[offset+1]==5||b[offset+1]==6)){
            auto t=tex_le(b,offset+4,2);
            if(t>size||size-t<8)throw std::runtime_error("CAT native header bounds");
            clip=tex_le(b,offset+t,2);
            if(clip>size||clip<t+8)throw std::runtime_error("CAT native length bounds");
        }
        out.push_back({i,id,offset,size,clip});
    }
    return out;
}
inline CatNative roster_cat_clip(std::span<const uint8_t> b,const RosterCatRecord& r){
    if(!r.clip_bytes||r.offset>b.size()||r.clip_bytes>b.size()-r.offset)
        throw std::runtime_error("Not a supported native skeletal CAT clip");
    return CatNative(std::vector<uint8_t>(b.begin()+r.offset,b.begin()+r.offset+r.clip_bytes));
}
struct RosterClipRef {std::string archive;RosterCatRecord record;};
class RosterClipCatalog {
    std::map<std::string,Bytes> archives;
    std::vector<RosterClipRef> refs;
    std::vector<std::string> names, roster_archives;
    void read_names(std::span<const uint8_t> b){
        constexpr size_t pool=0xd344;
        if(b.size()<pool||tex_le(b,0,4)!=0x5248434b||tex_le(b,4,4)!=64||
           tex_le(b,8,4)!=508||tex_le(b,0x9650,4)!=557||tex_le(b,pool-4,4)!=b.size()-pool)return;
        for(unsigned i=0;i<557;++i){
            size_t offset=tex_le(b,0x9654+28*i,4);
            if(offset>=b.size()-pool)return;
            auto first=b.begin()+pool+offset,last=std::find(first,b.end(),0);
            if(last==b.end())return;
            names.emplace_back(first,last);
        }
        for(unsigned i=0;i<64;++i){
            std::string code;
            for(unsigned j=0;j<2;++j)code+=static_cast<char>(std::tolower(b[12+508*i+504+j]));
            roster_archives.push_back(code+".cat");
        }
    }
public:
    explicit RosterClipCatalog(const PSXDisc& disc){
        RosterResources r(disc);
        for(auto& a:RosterResources::members(r.archive("DATA.BIG"),"DATA.BIG")){
            if(a.name=="wrestler.pch")read_names(a.data);
            if(!a.name.ends_with(".cat"))continue;
            auto bytes=RosterResources::decoded(a.data);
            auto records=roster_cat_records(bytes);
            for(auto x:records)if(x.clip_bytes)refs.push_back({a.name,x});
            if(!archives.emplace(a.name,std::move(bytes)).second)throw std::runtime_error("Duplicate CAT archive");
        }
    }
    std::string move_name(unsigned id)const{return id<names.size()?names[id]:"";}
    std::string roster_archive(unsigned row)const{return row<roster_archives.size()?roster_archives[row]:"";}
    const std::vector<RosterClipRef>& entries()const{return refs;}
    CatNative load(size_t i)const{auto& ref=refs.at(i);return roster_cat_clip(archives.at(ref.archive),ref.record);}
};
}

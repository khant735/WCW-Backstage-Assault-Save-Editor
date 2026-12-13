#pragma once
#include "roster_resources.hpp"
#include <set>
#include "../native/vulkan/animation/wcw_cat_native.hpp"
namespace wcw {
struct RosterCatRecord {unsigned ordinal;uint32_t id;size_t offset,bytes,clip_bytes;};
// DATA.BIG/*.cat: count, count relative 32-bit offsets, then records
// {move ID, payload length, payload}. A native 5/6 clip's internal data
// first-section key end excludes its events and any later section. Preserve both.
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
    if(!r.clip_bytes||r.offset>b.size()||r.bytes>b.size()-r.offset||r.clip_bytes>r.bytes)
        throw std::runtime_error("Not a supported native skeletal CAT clip");
    return CatNative(std::vector<uint8_t>(b.begin()+r.offset,b.begin()+r.offset+r.bytes));
}
struct RosterClipRef {std::string archive;RosterCatRecord record;};
// USA wrestler.pch. Keep the original sparse assignment fields and four
// link fields: equal IDs are not necessarily equal animation payloads.
struct RosterMove {
    std::string name,code;
    std::array<uint16_t,4> links{};
};
struct RosterMovePreset {
    std::string archive;
    std::array<uint16_t,155> fields{};
    std::set<unsigned> assigned()const{
        std::set<unsigned> ids;
        for(auto id:fields)if(id&&id!=65535)ids.insert(id);
        return ids;
    }
};
struct RosterMoveTable {
    std::vector<RosterMove> moves;
    std::array<RosterMovePreset,64> presets{};
};
inline RosterMoveTable read_roster_move_table(std::span<const uint8_t> b){
    constexpr size_t pool=0xd344,table=0x9654;
    constexpr unsigned count=557;
    if(b.size()<pool||tex_le(b,0,4)!=0x5248434b||tex_le(b,4,4)!=64||
       tex_le(b,8,4)!=508||tex_le(b,table-4,4)!=count||tex_le(b,pool-4,4)!=b.size()-pool)
        throw std::runtime_error("Unsupported wrestler.pch move table");
    auto str=[&](size_t p){
        size_t offset=tex_le(b,p,4);
        if(offset>=b.size()-pool)throw std::runtime_error("Move string offset");
        auto first=b.begin()+pool+offset,last=std::find(first,b.end(),0);
        if(last==b.end())throw std::runtime_error("Unterminated move string");
        return std::string(first,last);
    };
    RosterMoveTable out;
    for(unsigned i=0;i<count;++i){
        auto at=table+28*i;
        RosterMove move{str(at),str(at+4),{}};
        for(unsigned j=0;j<4;++j){
            auto id=tex_le(b,at+14+2*j,2);
            if(id!=65535&&id>=count)throw std::runtime_error("Move link ID");
            move.links[j]=uint16_t(id);
        }
        out.moves.push_back(std::move(move));
    }
    for(unsigned i=0;i<out.presets.size();++i){
        auto at=12+508*i;auto& row=out.presets[i];
        for(unsigned j=0;j<2;++j){
            auto code=b[at+504+j];
            if(!((code>='a'&&code<='z')||(code>='A'&&code<='Z')))
                throw std::runtime_error("Roster CAT code");
            row.archive+=static_cast<char>(std::tolower(code));
        }
        row.archive+=".cat";
        for(unsigned j=0;j<row.fields.size();++j){
            auto id=tex_le(b,at+(j==154?494:42+2*j),2);
            if(id!=65535&&id>=count)throw std::runtime_error("Preset move ID");
            row.fields[j]=uint16_t(id);
        }
    }
    return out;
}
struct RosterLinkedClip {
    unsigned field; // Byte offset within the original 28-byte move record.
    unsigned id;
    size_t index;
};
class RosterClipCatalog {
    std::map<std::string,Bytes> archives;
    std::vector<RosterClipRef> refs;
    std::optional<RosterMoveTable> table;
    std::map<std::pair<std::string,unsigned>,std::vector<size_t>> lookup;
public:
    explicit RosterClipCatalog(const PSXDisc& disc){
        RosterResources r(disc);
        for(auto& a:RosterResources::members(r.archive("DATA.BIG"),"DATA.BIG")){
            if(a.name=="wrestler.pch"){
                if(table)throw std::runtime_error("Duplicate wrestler.pch");
                table=read_roster_move_table(RosterResources::decoded(a.data));
            }
            if(!a.name.ends_with(".cat"))continue;
            auto bytes=RosterResources::decoded(a.data);
            auto records=roster_cat_records(bytes);
            for(auto x:records)if(x.clip_bytes){
                lookup[{a.name,x.id}].push_back(refs.size());
                refs.push_back({a.name,x});
            }
            if(!archives.emplace(a.name,std::move(bytes)).second)throw std::runtime_error("Duplicate CAT archive");
        }
        if(!table)throw std::runtime_error("Missing wrestler.pch");
    }
    std::string move_name(unsigned id)const{return id<table->moves.size()?table->moves[id].name:"";}
    std::string move_code(unsigned id)const{return id<table->moves.size()?table->moves[id].code:"";}
    std::string roster_archive(unsigned row)const{return row<table->presets.size()?table->presets[row].archive:"";}
    const RosterMovePreset& preset(unsigned row)const{return table->presets.at(row);}
    const std::vector<RosterClipRef>& entries()const{return refs;}
    CatNative load(size_t i)const{auto& ref=refs.at(i);return roster_cat_clip(archives.at(ref.archive),ref.record);}
    std::vector<size_t> find(const std::string& archive,unsigned id)const{
        auto i=lookup.find({archive,id});
        return i==lookup.end()?std::vector<size_t>{}:i->second;
    }
    std::vector<size_t> assigned_clips(unsigned row)const{
        const auto& p=preset(row);std::vector<size_t> out;
        for(auto id:p.assigned()){
            auto clips=find(p.archive,id);
            out.insert(out.end(),clips.begin(),clips.end());
        }
        return out;
    }
    // Do not search unrelated wrestler archives or arbitrarily pick a
    // variant. Return every exact record in the source bank and BASE.
    // Link roles, timing and relative placement remain game-code questions.
    std::vector<RosterLinkedClip> linked_clips(size_t index)const{
        auto& ref=refs.at(index);std::vector<RosterLinkedClip> out;
        if(ref.record.id>=table->moves.size())return out;
        auto& move=table->moves[ref.record.id];
        for(unsigned j=0;j<move.links.size();++j){
            auto id=move.links[j];if(id==65535)continue;
            auto add=[&](const std::string& archive){
                for(auto i:find(archive,id))out.push_back({14+2*j,id,i});
            };
            add(ref.archive);
            if(ref.archive!="base.cat")add("base.cat");
        }
        return out;
    }
};
}

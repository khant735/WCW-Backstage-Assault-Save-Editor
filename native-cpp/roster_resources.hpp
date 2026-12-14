#pragma once
#include "roster_layers.hpp"
#include "native_appearance_ids.hpp"
#include "psx_disc.hpp"
#include <iomanip>
namespace wcw {
struct RosterResource {std::string name,path;std::vector<std::uint8_t> data;};
struct CostumeResources {
    std::vector<RosterResource> textures;std::vector<std::uint8_t> preset;
    NativeAppearanceIds appearance_ids(std::uint32_t flags=0) const {
        return resolve_native_appearance(preset,flags);
    }
};
struct SkinResources {std::string palette_name;std::vector<std::uint8_t> palette;std::vector<RosterResource> layers;};
class RosterResources {
    const PSXDisc& disc;
    std::map<std::string,std::vector<std::uint8_t>> cache;
    static std::string lower(std::string s){for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
    static std::string number(unsigned n,unsigned width,bool hex=false){std::ostringstream s;if(hex)s<<std::uppercase<<std::hex;s<<std::setw(width)<<std::setfill('0')<<n;return s.str();}
public:
    explicit RosterResources(const PSXDisc& d):disc(d){}
    static std::vector<std::uint8_t> decoded(std::span<const std::uint8_t> b){
        std::vector<std::uint8_t> out(b.begin(),b.end());
        for(int i=0;i<32;++i){if(out.size()<2||out[1]!=0xfb||(out[0]!=0x10&&out[0]!=0x11))return out;out=decode_refpack(out).bytes;}
        throw std::runtime_error("RefPack nesting limit");
    }
    const std::vector<std::uint8_t>& archive(const std::string& name){
        if(cache.contains(name))return cache.at(name);
        std::vector<std::string> matches;
        for(auto& [n,e]:disc.entries){auto pos=n.find_last_of('/');if(lower(n.substr(pos==std::string::npos?0:pos+1))==lower(name))matches.push_back(n);}
        if(matches.size()!=1)throw std::runtime_error("Missing or ambiguous archive: "+name);
        return cache.emplace(name,decoded(disc.read(matches[0]))).first->second;
    }
    static std::vector<RosterResource> members(std::span<const std::uint8_t> b,const std::string& path){
        auto data=decoded(b);std::vector<RosterResource> out;unsigned i=0;
        for(auto& e:big_entries(data,true)){if(e.offset>data.size()||e.size>data.size()-e.offset)throw std::runtime_error("Member bounds");
            out.push_back({lower(e.name),path+"/["+std::to_string(i++)+"] "+e.name,{data.begin()+e.offset,data.begin()+e.offset+e.size}});}
        return out;
    }
    static RosterResource member(std::span<const std::uint8_t> b,const std::string& path,const std::string& name){
        auto all=members(b,path);std::optional<RosterResource> found;
        for(auto& r:all)if(r.name==lower(name)){if(found)throw std::runtime_error("Ambiguous member: "+name);found=std::move(r);}
        if(!found)throw std::runtime_error("Missing member: "+name);return std::move(*found);
    }
    // FLUFF 800E8A68 uses the hair menu index minus one (except zero)
    // to look up the shared PUP texture ID at 8010FB50. 800E792C
    // selects descriptor 2:0 only when the native mesh is not 0 or 20.
    void shared_hair(CostumeResources& c){
        unsigned menu=c.preset.at(3);
        auto ids=c.appearance_ids();
        if(ids.hair==0||ids.hair==20)return;
        auto& fluff=archive("FLUFF.OVR");
        constexpr unsigned offset=0x8010fb50-0x800b1b20;
        if(menu>31||fluff.size()<offset+31)throw std::runtime_error("Hair texture table bounds");
        unsigned selector=fluff[offset+(menu?menu-1:0)];
        if(!selector||selector>9)throw std::runtime_error("Unsupported native hair texture selector");
        auto name=lower("hair_0"+number(selector,2,true)+".pup");
        std::vector<std::string> names;for(auto& r:c.textures)names.push_back(r.name);
        auto span=partition_costume_layers(names,c.preset).at(1);
        if(span.first!=span.second){
            if(span.second!=span.first+1||names[span.first]!=name)
                throw std::runtime_error("Shared hair override mismatch");
            return;
        }
        c.textures.insert(c.textures.begin()+span.first,member(archive("CAW_PSX.BIG"),"CAW_PSX.BIG",name));
    }
    // FLUFF 800E7908 writes the fringe/bangs selector into head
    // descriptor 14. Preset selector 39 is separate from the hair mesh.
    void shared_bangs(CostumeResources& c){
        unsigned selector=c.preset.at(39);
        if(!selector||selector==255)return;
        if(selector>6)throw std::runtime_error("Unsupported bangs selector");
        auto name=lower("bangs0"+number(selector,2,true)+".pup");
        std::vector<std::string> names;for(auto& r:c.textures)names.push_back(r.name);
        auto [first,end]=partition_costume_layers(names,c.preset).front();
        for(auto i=first;i<end;++i)if(names[i].starts_with("bangs0")){
            if(names[i]!=name)throw std::runtime_error("Bangs override mismatch");
            return;
        }
        c.textures.insert(c.textures.begin()+end,member(archive("CAW_PSX.BIG"),"CAW_PSX.BIG",name));
    }
    void face_paint(CostumeResources& c){
        unsigned selector=c.preset.at(5);if(!selector||selector==255)return;if(selector>38)throw std::runtime_error("Face paint selector");
        auto name="masks"+number(selector,3,true)+".pup";std::vector<std::string> names;
        for(auto& r:c.textures)names.push_back(r.name);
        auto [first,end]=partition_costume_layers(names,c.preset).front();
        std::istringstream in(regions_layout[0].order);std::vector<std::string> order;std::string token;while(in>>token)order.push_back(token);
        auto rank=std::find(order.begin(),order.end(),"masks0");std::size_t at=end,count=0;
        for(auto i=first;i<end;++i){auto family=names[i].substr(0,6);if(family=="masks0"){++count;if(names[i]!=lower(name))throw std::runtime_error("Face paint mismatch");}
            if(at==end&&std::find(order.begin(),order.end(),family)>rank)at=i;}
        if(count>1)throw std::runtime_error("Duplicate face paint");if(count)return;
        c.textures.insert(c.textures.begin()+at,member(archive("CAW_PSX.BIG"),"CAW_PSX.BIG",name));
    }
    CostumeResources costume(unsigned wrestler,unsigned slot){
        if(wrestler>=64||slot>=4)throw std::runtime_error("Costume index");
        auto root=member(archive("COSTUMES.BIG"),"COSTUMES.BIG","costu"+number(wrestler*10+slot,3)+".big");
        CostumeResources c;for(auto& r:members(root.data,root.path))if(r.name.ends_with(".pup"))c.textures.push_back(std::move(r));
        if(c.textures.empty())throw std::runtime_error("No costume PUPs");
        auto p=member(archive("CAW_DATA.BIG"),"CAW_DATA.BIG","cawbin.big");
        p=member(p.data,p.path,"cawcobin.big");p=member(p.data,p.path,"cawco"+number(wrestler,3)+".bin");
        auto preset=decoded(p.data);if(preset.size()!=984)throw std::runtime_error("Costume preset size");
        c.preset.assign(preset.begin()+slot*246,preset.begin()+(slot+1)*246);face_paint(c);shared_hair(c);shared_bangs(c);return c;
    }
    SkinResources skin(std::span<const std::uint8_t> preset){
        auto [bank,name]=skin_selection(preset);auto& data=archive("CAW_DATA.BIG");
        auto pal=member(data,"CAW_DATA.BIG","skinpals.big");
        SkinResources s{name,decoded(member(pal.data,pal.path,name).data),{}};
        if(s.palette.size()!=512)throw std::runtime_error("Skin PAL size");
        auto root=member(data,"CAW_DATA.BIG","skint_"+number(bank,2)+".big");
        for(unsigned i=0;i<8;++i)s.layers.push_back(member(root.data,root.path,"skint"+number(i,1)+number(bank,2)+".pup"));
        return s;
    }
};
}

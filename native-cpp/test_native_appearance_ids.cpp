#include "roster_resources.hpp"
#include <cstdlib>
#include <cstdio>
#include <iostream>
void require(bool ok) { if(!ok) std::abort(); }
int main(int argc,char** argv){
    for(unsigned body=0;body<256;++body){
        for(unsigned hair=0;hair<32;++hair){
            for(unsigned f=0;f<4;++f){
                std::uint32_t flags=(f&1?wcw::large_women_mask:0)|(f&2?wcw::tiny_mode_mask:0);
                auto ids=wcw::apply_native_body_cheats(body,hair,flags);
                bool large=(f&1)&&(body==6||body==7);
                require(ids.body==(large?4:body));
                require(ids.hair==(large?6:hair));
                require(ids.scale_multiplier_q16==(f&2?0x8000u:0x10000u));
            }
        }
    }
    std::array<std::uint8_t,246> p{};p[0]=6;p[3]=14;
    auto ids=wcw::resolve_native_appearance(p);
    require(ids.body==7&&ids.hair==13);
    auto cheat=wcw::resolve_native_appearance(p,wcw::large_women_mask|wcw::tiny_mode_mask);
    require(cheat.body==4&&cheat.hair==6&&cheat.scale_multiplier_q16==0x8000);
    require(p[0]==6&&p[3]==14);
    p[0]=7; p[3]=31; ids=wcw::resolve_native_appearance(p);
    require(ids.body==6&&ids.hair==20);
    wcw::CostumeResources costume;
    costume.preset.assign(p.begin(),p.end());
    auto from_resource=costume.appearance_ids(wcw::large_women_mask);
    require(from_resource.body==4&&from_resource.hair==6&&costume.preset[0]==7);
    p[0]=255;
    try { wcw::resolve_native_appearance(p); require(false); }
    catch(const std::invalid_argument&) {}
    // Optional, user-supplied asset regression (no copyrighted assets embedded).
    if(argc==2) {
        std::ifstream f(argv[1],std::ios::binary);
        require(bool(f));
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
        auto cawbin=wcw::RosterResources::member(bytes,"CAW_DATA.BIG","cawbin.big");
        auto table=wcw::RosterResources::member(cawbin.data,cawbin.path,"cawcobin.big");
        unsigned count=0,normal=0,large=0;
        for(unsigned w=0;w<64;++w) {
            char name[32]; std::snprintf(name,sizeof(name),"cawco%03u.bin",w);
            auto member=wcw::RosterResources::member(table.data,table.path,name);
            auto decoded=wcw::RosterResources::decoded(member.data);
            require(decoded.size()==984);
            for(unsigned s=0;s<4;++s) {
                wcw::CostumeResources c;
                c.preset.assign(decoded.begin()+s*246,decoded.begin()+(s+1)*246);
                auto before=c.preset;
                auto native=c.appearance_ids();
                auto modified=c.appearance_ids(wcw::large_women_mask);
                const bool female=c.preset[0]==6||c.preset[0]==7;
                normal+=c.preset[0]==6; large+=c.preset[0]==7;
                require(modified.body==(female?4:native.body));
                require(modified.hair==(female?6:native.hair));
                require(before==c.preset);
                ++count;
            }
        }
        require(count==256&&normal==36&&large==8);
        std::cout<<count<<" original disc costume presets PASS; "<<normal
                 <<" female, "<<large<<" large female\n";
    }
}

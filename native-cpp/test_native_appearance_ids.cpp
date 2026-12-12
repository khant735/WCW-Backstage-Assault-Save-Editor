#include "roster_resources.hpp"
#include <cstdlib>
void require(bool ok) { if(!ok) std::abort(); }
int main(){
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
}

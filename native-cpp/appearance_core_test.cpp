#include "appearance_core.hpp"
#include "roster_core.hpp"
#include <vector>
int main() {
    wcw::Save s{};
    wcw::set_caw_names(s,0,"Jeff","Jarrett");
    if(wcw::caw_names(s,0)[1]!="Jarrett") return 1;
    wcw::set_caw(s,0,{1,2,3,4,5,6,7,8},10);
    if(wcw::caw_values(s,0).attrs[7]!=8) return 2;
    wcw::set_appearance_selector(s,0,5,3);
    wcw::set_colour_parameter(s,0,5,0,{1,2,3,4});
    std::array<int,1> selected{5};
    wcw::copy_appearance_groups(s,1,s,0,selected);
    auto b=wcw::caw_base(1);
    if(s[b+0x176]!=3 || s[b+0x1dc]!=1) return 3;
    std::vector<std::uint8_t> presets(64*984);
    presets[5]=4;
    wcw::import_costume_preset(s,1,0,0,presets);
    if(s[b+0x176]!=4 || s[b+0x192]!=10) return 4;
    auto old=s;
    presets[5]=254;
    try { wcw::import_costume_preset(s,1,0,0,presets); return 5; }
    catch(const std::invalid_argument&) {}
    if(s!=old) return 6;
    wcw::set_bonus(s,4,16);
    wcw::set_costume_locked(s,4,true);
    if(s[0x43d]!=16 || !(s[0x288]&16)) return 7;
    return 0;
}

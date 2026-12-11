#include "appearance_core.hpp"
#include "roster_core.hpp"
#include <vector>
#include "pup_descriptor_compositor.hpp"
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
    // Synthetic EB624 regression: boundary 32 -> row 12.
    std::vector<std::uint8_t> fluff(0x8010fc74-0x800b1b20+256);
    constexpr unsigned base=0x800b1b20;
    for(unsigned i=0;i<11;++i) fluff[0x8010fc44-base+i]=128- (i?6+9*i:0);
    fluff[0x8010fc44-base+10]=32;
    fluff[0x8010fc74-base+1]=96;
    wcw::IndexedPup dst; dst.width=2; dst.height=14;
    dst.stage.pixels.assign(28,7); dst.stage.histogram[7]=28;
    dst.stage.palette[7]=0x1234;
    wcw::IndexedPup mask; mask.width=2; mask.height=2;
    mask.stage.pixels={1,0,0,1};
    wcw::IndexedDescriptor d{0,0,0,3,"ripsh2"};
    if(!wcw::apply_sleeve_descriptor(d,dst,mask,fluff,1)) return 8;
    for(unsigned i=0;i<28;++i)
      if(dst.stage.pixels[i]!=((i==24||i==27)?0:7)) return 9;
    if(dst.stage.histogram[0]!=2||dst.stage.histogram[7]!=26||
       dst.stage.palette[7]!=0x1234) return 10;
    return 0;
}

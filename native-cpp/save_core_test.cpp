#include "roster_core.hpp"
int main() {
    wcw::Save s{};
    wcw::set_setting(s,1,16);
    if(s[0x209]!=16 || s[0x205]!=127) return 1;
    wcw::set_setting(s,1,8);
    if(s[0x205]!=63) return 2;
    s[0x20C]=0x80; s[0x20D]=0xAB;
    wcw::set_option(s,1,true);
    if(s[0x20C]!=0x82 || s[0x20D]!=0xAB) return 3;
    wcw::set_wrestler_locked(s,63,true);
    if(s[0x287]!=128) return 4;
    wcw::set_wrestler_locked(s,63,false);
    if(s[0x287]!=0) return 5;
    s[0x292]=255; wcw::unlock_arena(s,6);
    if(s[0x292]!=191) return 6;
    wcw::repair(s);
    auto copy=s; wcw::repair(s);
    if(copy!=s) return 7;
    try { wcw::set_setting(s,4,0); return 8; }
    catch(const std::invalid_argument&) {}
    if(wcw::costume_roster_index(19)!=30 || wcw::costume_roster_index(18)!=29)return 9;
    for(int id:wcw::costume_groups){
        s.fill(255);
        auto expected=s;
        expected[0x288+id/8]^=static_cast<std::uint8_t>(1u<<(id%8));
        wcw::set_costume_locked(s,id,false);
        if(s!=expected)return 10;
        wcw::set_costume_locked(s,id,true);
        if(s[0x288+id/8]!=255)return 11;
    }
    std::array<bool,64> seen{};
    for(int row=0;row<64;++row){
        int id=wcw::roster_lock_ids[row];
        if(id<0||id>=64||seen[id])return 12;
        seen[id]=true;
        s.fill(255);
        auto expected=s;
        expected[0x280+id/8]^=static_cast<std::uint8_t>(1u<<(id%8));
        wcw::set_roster_locked(s,row,false);
        if(s!=expected)return 13;
        wcw::set_roster_locked(s,row,true);
        expected.fill(255);
        if(s!=expected)return 14;
    }
    if(wcw::roster_lock_ids[62]!=52||wcw::roster_lock_ids[39]!=56)return 15;
    return 0;
}

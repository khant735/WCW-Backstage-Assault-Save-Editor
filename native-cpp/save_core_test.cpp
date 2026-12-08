#include "save_core.hpp"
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
    return 0;
}

#include "save_io.hpp"
#include "moveset_core.hpp"
#include "hex_core.hpp"
int main() {
    wcw::Save s{}; s[0]='S'; s[1]='C';
    wcw::repair(s);
    if(!wcw::checksums_valid(s) || wcw::decode_save(s)!=s) return 1;
    std::vector<std::uint8_t> card(131072);
    card[0]='M'; card[1]='C';
    card[128]=0x51; card[133]=0x40; card[136]=2;
    constexpr std::string_view name="BASLUS-01274WCWBSA";
    std::copy(name.begin(),name.end(),card.begin()+138);
    card[384]=0x53;
    for(int i:{1,3}) for(int j=0;j<127;++j) card[i*128+127]^=card[i*128+j];
    std::copy_n(s.begin(),8192,card.begin()+8192);
    std::copy_n(s.begin()+8192,8192,card.begin()+3*8192);
    if(wcw::decode_save(card)!=s) return 2;
    card[255]^=1;
    try { wcw::decode_save(card); return 3; } catch(const std::runtime_error&) {}
    auto old=s;
    wcw::set_hex_byte(s,0x208,15);
    auto d=wcw::diff(old,s);
    if(d.size()!=1 || d[0].offset!=0x208 || d[0].xor_bits!=15) return 4;
    try { wcw::set_hex_byte(s,0x200,0); return 5; } catch(const std::invalid_argument&) {}
    std::array<std::uint8_t,310> moves{}; moves.fill(0x55);
    wcw::set_moveset(s,0,moves);
    if(wcw::get_moveset(s,0)!=moves) return 6;
    return 0;
}

#pragma once
#include "save_core.hpp"
#include <string>
#include <string_view>
#include <numeric>
namespace wcw {
inline std::size_t caw_base(int slot) {
    if(slot<0 || slot>=8) throw std::invalid_argument("Invalid CAW slot");
    return 0x504+static_cast<std::size_t>(slot)*0x398;
}
struct CawValues {
    std::size_t base;
    unsigned ident, other;
    std::array<int,8> attrs;
    unsigned points, ninth;
};
inline CawValues caw_values(const Save& data,int slot) {
    auto b=caw_base(slot);
    CawValues v{b,data[b+0x30],data[b+0x33],{},data[b+0x31],static_cast<unsigned>(data[b+0x170]&15)};
    for(int i=0;i<8;++i) v.attrs[i]=(data[b+0x16c+i/2]>>(4*(i%2)))&15;
    return v;
}
inline void require_editable(const CawValues& v) {
    if(v.ident>=64 || v.other==255) throw std::invalid_argument("Empty or uncertain CAW record is protected");
}
inline void set_caw(Save& data,int slot,const std::array<int,8>& attrs,int points,bool experimental=false) {
    auto v=caw_values(data,slot);
    require_editable(v);
    for(auto a:attrs) if(a<0 || a>(experimental?15:10)) throw std::invalid_argument("Invalid attribute");
    if(points<0 || points>70 || (!experimental && std::accumulate(attrs.begin(),attrs.end(),points)>70))
        throw std::invalid_argument("Invalid point total");
    for(int i=0;i<4;++i) data[v.base+0x16c+i]=static_cast<std::uint8_t>(attrs[2*i]|(attrs[2*i+1]<<4));
    data[v.base+0x31]=static_cast<std::uint8_t>(points);
}
inline std::array<std::string,2> caw_names(const Save& data,int slot) {
    auto b=caw_base(slot);
    std::array<std::string,2> result;
    constexpr char hex[]="0123456789abcdef";
    for(int n=0;n<2;++n) for(int i=0;i<22;++i) {
        auto c=data[b+n*22+i];
        if(!c) break;
        if(c<128) result[n].push_back(static_cast<char>(c));
        else { result[n]+="\\x"; result[n]+=hex[c>>4]; result[n]+=hex[c&15]; }
    }
    return result;
}
inline void set_caw_names(Save& data,int slot,std::string_view first,std::string_view second) {
    auto v=caw_values(data,slot); require_editable(v);
    std::array<std::string_view,2> names{first,second};
    for(auto name:names) {
        if(name.size()>21) throw std::invalid_argument("Name too long");
        for(unsigned char c:name) if(c<32 || c>126) throw std::invalid_argument("Printable ASCII required");
    }
    for(int n=0;n<2;++n) {
        auto b=v.base+n*22; auto name=names[n];
        bool same=data[b+name.size()]==0;
        for(std::size_t i=0;i<name.size();++i) same= same && data[b+i]==static_cast<unsigned char>(name[i]);
        if(same) continue;
        for(std::size_t i=0;i<name.size();++i) data[b+i]=static_cast<std::uint8_t>(name[i]);
        data[b+name.size()]=0;
    }
}
}

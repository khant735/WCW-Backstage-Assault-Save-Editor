#pragma once
#include "save_core.hpp"
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <vector>
#include <string_view>
namespace wcw {
inline Save decode_save(std::span<const std::uint8_t> b) {
    Save data{};
    if(b.size()==data.size() && b[0]=='S' && b[1]=='C') {
        std::copy(b.begin(),b.end(),data.begin()); return data;
    }
    if(b.size()!=131072 || b[0]!='M' || b[1]!='C') throw std::runtime_error("Unsupported save format");
    auto frame=[&](int i) {
        auto f=b.subspan(i*128,128);
        unsigned checksum=0;
        for(auto v:f) checksum^=v;
        if(checksum) throw std::runtime_error("Invalid directory checksum");
        return f;
    };
    constexpr std::string_view name="BASLUS-01274WCWBSA";
    for(int i=1;i<=15;++i) {
        auto f=frame(i);
        if(f[0]!=0x51 || !std::equal(name.begin(),name.end(),f.begin()+10) ||
           !std::all_of(f.begin()+10+name.size(),f.begin()+30,[](auto v){return v==0;})) continue;
        unsigned size=0;
        for(int k=0;k<4;++k) size|=static_cast<unsigned>(f[4+k])<<(8*k);
        int j=(f[8]|(f[9]<<8))+1;
        if(size!=16384 || j<1 || j>15 || j==i || frame(j)[0]!=0x53)
            throw std::runtime_error("Invalid block chain");
        std::copy_n(b.begin()+i*8192,8192,data.begin());
        std::copy_n(b.begin()+j*8192,8192,data.begin()+8192);
        if(data[0]!='S'||data[1]!='C') throw std::runtime_error("Invalid save header");
        return data;
    }
    throw std::runtime_error("No WCW save found");
}
inline Save load_save(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto size=in.tellg();
    if(size!=16384 && size!=131072) throw std::runtime_error("Unsupported save size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(size));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),b.size())) throw std::runtime_error("Save read failed");
    return decode_save(b);
}
inline bool checksums_valid(const Save& data) {
    auto copy=data; repair(copy);
    for(auto r:regions)
        if(copy[r[0]]!=data[r[0]] || copy[r[0]+1]!=data[r[0]+1]) return false;
    return true;
}
// Export only to a new path; original save remains unchanged.
// Caller must use a private destination directory (not a concurrent writer).
inline void export_save(const std::filesystem::path& path,const Save& source) {
    if(std::filesystem::exists(std::filesystem::symlink_status(path)))
        throw std::runtime_error("Destination already exists");
    auto data=source; repair(data);
    std::ofstream out(path,std::ios::binary);
    if(!out) throw std::runtime_error("Cannot create save");
    out.write(reinterpret_cast<const char*>(data.data()),data.size());
    out.close();
    if(!out) throw std::runtime_error("Save write failed; destination may be incomplete");
}
}

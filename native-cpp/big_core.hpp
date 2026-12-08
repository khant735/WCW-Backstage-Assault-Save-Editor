#pragma once
#include <cstdint>
#include <span>
#include <vector>
#include <string>
#include <stdexcept>
#include <algorithm>
namespace wcw {
struct BigEntry { std::string name; std::size_t offset,size; };
inline std::vector<BigEntry> big_entries(std::span<const std::uint8_t> b,bool occurrences=false) {
    auto be=[&](std::size_t p,unsigned n) {
        if(p>b.size() || n>b.size()-p) throw std::runtime_error("Truncated BIG field");
        std::size_t v=0; for(unsigned i=0;i<n;++i) v=(v<<8)|b[p+i]; return v;
    };
    std::size_t end,count,p,width;
    if(b.size()>=6 && b[0]==0xc0 && b[1]==0xfb) {
        end=be(2,2)+4; count=be(4,2); p=6; width=3;
    } else if(b.size()>=16 && b[0]=='B' && b[1]=='I' && b[2]=='G' && (b[3]=='F'||b[3]=='4')) {
        count=be(8,4); end=be(12,4); p=16; width=4;
    } else throw std::runtime_error("Unsupported BIG signature");
    if(end<p || end>b.size() || count>(end-p)/(2*width+1)) throw std::runtime_error("Invalid BIG directory");
    std::vector<BigEntry> out;
    for(std::size_t i=0;i<count;++i) {
        if(end-p<2*width+1) throw std::runtime_error("Truncated BIG entry");
        auto offset=be(p,width),size=be(p+width,width);
        p+=2*width;
        auto q=p; while(q<end && b[q]) ++q;
        if(q==end || offset<end || offset>b.size() || size>b.size()-offset) throw std::runtime_error("Invalid BIG entry");
        std::string name(b.begin()+p,b.begin()+q);
        if(!occurrences && std::any_of(out.begin(),out.end(),[&](const auto& e){return e.name==name;})) throw std::runtime_error("Duplicate BIG entry");
        out.push_back({name,offset,size}); p=q+1;
    }
    return out;
}
}

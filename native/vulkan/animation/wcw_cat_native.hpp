#pragma once
#include <vector>
#include <cstdint>
#include <stdexcept>
#include <algorithm>
#include <utility>
#include <cstddef>
#include <array>
namespace wcw {
struct CatChannel {uint32_t word; int32_t base,scale;};
// Four original little-endian halfwords. Preserve unsigned raw words, including
// special/out-of-range time codes and signed parameter bit patterns.
using CatEvent=std::array<uint16_t,4>;
struct CatSection {
    size_t header{},key_start{},key_end{};
    unsigned duration{};
    std::vector<CatChannel> channels;
    std::vector<CatEvent> events;
};
enum class CatTimingReference { not_applicable, inline_bitmap, referenced_bitmap,
    referenced_header, referenced_nonbitmap, invalid_index };
class CatNative {
    std::vector<uint8_t> b;
    std::vector<CatSection> sections_;
    uint32_t read(size_t p,unsigned n,size_t limit) const {
        if(p>limit||n>limit-p||limit>b.size())throw std::runtime_error("CAT bounds");
        uint32_t v=0;for(unsigned i=0;i<n;i++)v|=uint32_t(b[p+i])<<(8*i);return v;
    }
    uint32_t read(size_t p,unsigned n)const{return read(p,n,b.size());}
    static int64_t signed32(uint32_t v){return v<0x80000000u?v:int64_t(v)-4294967296LL;}
    static int64_t floorShift10(int64_t v){return v>=0?v/1024:-((-v+1023)/1024);}
public:
    // Complete record payload, including all section headers, compressed keys
    // and event records. Section key ends are absolute offsets, not lengths
    // relative to the section header. Never sample through an event boundary.
    explicit CatNative(std::vector<uint8_t> bytes):b(std::move(bytes)) {
        auto f=read(1,1);if(f!=5&&f!=6)throw std::runtime_error("CAT format");
        unsigned ns=read(3,1);if(!ns||4+2*ns>b.size())throw std::runtime_error("CAT section count");
        size_t headers_end=4+2*ns;
        for(unsigned k=0;k<ns;++k){
            auto t=read(4+2*k,2);
            if(t<headers_end||t+8>b.size())throw std::runtime_error("CAT section header");
            CatSection s;s.header=t;s.key_end=read(t,2);
            auto n=read(t+2,2),ne=read(t+4,2);s.duration=read(t+6,2);
            headers_end=t+8+8*n;
            if(!s.duration||headers_end>b.size()||s.key_end>b.size()||
               uint64_t(s.key_end)+8ull*ne>b.size())throw std::runtime_error("CAT section length");
            for(unsigned i=0;i<n;++i){auto p=t+8+8*i;
                s.channels.push_back({read(p,4),int32_t(read(p+4,2)^0x8000)-32768,int32_t(read(p+6,2)^0x8000)-32768});
            }
            for(unsigned i=0;i<ne;++i){CatEvent e{};for(unsigned j=0;j<4;++j)e[j]=uint16_t(read(s.key_end+8*i+2*j,2));s.events.push_back(e);}
            sections_.push_back(std::move(s));
        }
        size_t lower=headers_end;
        for(auto& s:sections_){
            if(s.key_end<lower)throw std::runtime_error("CAT overlapping sections");
            s.key_start=lower;
            for(auto x:s.channels)if((x.word>>18&31)&&((x.word&0x3ffff)<lower||(x.word&0x3ffff)>=s.key_end))
                throw std::runtime_error("CAT offset");
            lower=s.key_end+8*s.events.size();
        }
        if(lower!=b.size()&&(b.size()-lower!=2||read(lower,2)!=0xcdcd))
            throw std::runtime_error("CAT payload trailing bytes");
    }
    const auto& sections()const{return sections_;}
    const auto& channels()const{return sections_.front().channels;}
    unsigned duration()const{return sections_.front().duration;}
    // The shipped resolver follows the referenced word even if its offset
    // points into the clip header. Expose the anomaly without silently
    // replacing it with another bitmap or changing existing candidate poses.
    CatTimingReference timing_reference(size_t section,size_t channel) const {
        auto& s=sections_.at(section);auto w=s.channels.at(channel).word;
        if(!(w>>18&31)||(w>>23&3)==1)return CatTimingReference::not_applicable;
        auto v=read(w&0x3ffff,1,s.key_end);
        if(v&1)return CatTimingReference::inline_bitmap;
        auto i=v>>1;
        if(i>=s.channels.size())return CatTimingReference::invalid_index;
        auto ref=s.channels[i].word;auto off=ref&0x3ffff;
        if(off<s.key_start)return CatTimingReference::referenced_header;
        if(!(ref>>18&31)||(ref>>23&3)!=0||!(read(off,1,s.key_end)&1))return CatTimingReference::referenced_nonbitmap;
        return CatTimingReference::referenced_bitmap;
    }
    int32_t sample(size_t i,uint32_t tick)const{return sample(0,i,tick);}
    int32_t sample(size_t section,size_t i,uint32_t tick)const {
        const auto& s=sections_.at(section);auto x=s.channels.at(i);
        unsigned width=x.word>>18&31,mode=x.word>>23&3,o=x.word&0x3ffff;
        if(tick>=uint64_t(s.duration)*2184)throw std::runtime_error("CAT time");
        if(!width)return x.base;
        unsigned h=0,a=0,z=0,ta=0,tz=0;int scale=x.scale;
        if(mode==1){a=z=tick/2184;scale=2;}
        else{
            auto marker=read(o,1,s.key_end);h=(marker&1)?(s.duration+7)/8:1;
            unsigned ref=o;
            if(!(marker&1)){
                auto index=marker>>1;if(index>=s.channels.size())throw std::runtime_error("CAT timing index");
                ref=s.channels[index].word&0x3ffff;
            }
            std::vector<unsigned> k;
            for(unsigned f=0;f<s.duration;f++)if(read(ref+f/8,1,s.key_end)&(1u<<(f%8)))k.push_back(f);
            if(k.empty())throw std::runtime_error("CAT empty timing");
            auto it=std::lower_bound(k.begin(),k.end(),tick,[](unsigned f,uint32_t t){return uint64_t(f)*2184<t;});
            unsigned j=unsigned(it-k.begin());a=j?j-1:0;z=std::min<unsigned>(j,unsigned(k.size()-1));
            if(j<k.size()&&uint64_t(k[j])*2184==tick)a=z=j;
            ta=k[a];tz=k[z];
        }
        auto value=[&](unsigned index){
            uint64_t pos=uint64_t(index)*width;uint32_t code=0;
            for(unsigned bit=0;bit<width;bit++){auto p=pos+bit;code|=((read(o+h+p/8,1,s.key_end)>>(p%8))&1u)<<bit;}
            return signed32(uint32_t(x.base)+(code<<((5-scale)&31)));
        };
        auto v=value(a);if(a==z)return int32_t(v);auto w=value(z);
        auto factor=(int64_t(tick)-int64_t(ta)*2184)*1024/(int64_t(tz-ta)*2184);
        return int32_t(signed32(uint32_t(v+floorShift10(signed32(uint32_t((w-v)*factor))))));
    }
};
}

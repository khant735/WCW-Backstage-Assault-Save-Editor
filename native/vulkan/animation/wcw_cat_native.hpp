#pragma once
#include <vector>
#include <cstdint>
#include <stdexcept>
#include <algorithm>
#include <utility>
#include <cstddef>
namespace wcw {
struct CatChannel {uint32_t word; int32_t base,scale;};
class CatNative {
 std::vector<uint8_t> b; std::vector<CatChannel> c; unsigned duration_;
 uint32_t read(size_t p,unsigned n) const {if(p>b.size()||n>b.size()-p)throw std::runtime_error("CAT bounds");uint32_t v=0;for(unsigned i=0;i<n;i++)v|=uint32_t(b[p+i])<<(8*i);return v;}
 static int64_t signed32(uint32_t v){return v<0x80000000u?v:int64_t(v)-4294967296LL;}
 static int64_t floorShift10(int64_t v){return v>=0?v/1024:-((-v+1023)/1024);}
public:
 explicit CatNative(std::vector<uint8_t> bytes):b(std::move(bytes)) {auto f=read(1,1);if(f!=5&&f!=6)throw std::runtime_error("CAT format");auto t=read(4,2);if(read(t,2)!=b.size())throw std::runtime_error("CAT length");auto n=read(t+2,2);duration_=read(t+6,2);if(!duration_||t+8+8*n>b.size())throw std::runtime_error("CAT header");for(unsigned i=0;i<n;i++){auto p=t+8+8*i;c.push_back({read(p,4),int32_t(read(p+4,2)^0x8000)-32768,int32_t(read(p+6,2)^0x8000)-32768});}for(auto x:c)if((x.word>>18&31)&&((x.word&0x3ffff)<t+8+8*n||(x.word&0x3ffff)>=b.size()))throw std::runtime_error("CAT offset");}
 const auto& channels()const{return c;} unsigned duration()const{return duration_;}
 int32_t sample(size_t i,uint32_t tick)const {auto x=c.at(i);unsigned width=x.word>>18&31,mode=x.word>>23&3,o=x.word&0x3ffff;if(!width)return x.base;if(tick>=uint64_t(duration_)*2184)throw std::runtime_error("CAT time");unsigned h=0,a=0,z=0,ta=0,tz=0;int scale=x.scale;
 if(mode==1){a=z=tick/2184;scale=2;}else{h=(b.at(o)&1)?(duration_+7)/8:1;unsigned ref=o;if(!(b.at(o)&1))ref=c.at(b.at(o)>>1).word&0x3ffff;std::vector<unsigned> k;for(unsigned f=0;f<duration_;f++)if(read(ref+f/8,1)&(1u<<(f%8)))k.push_back(f);if(k.empty())throw std::runtime_error("CAT empty timing");auto it=std::lower_bound(k.begin(),k.end(),tick,[](unsigned f,uint32_t t){return uint64_t(f)*2184<t;});unsigned j=it-k.begin();a=j?j-1:0;z=std::min<unsigned>(j,k.size()-1);if(j<k.size()&&uint64_t(k[j])*2184==tick)a=z=j;ta=k[a];tz=k[z];}
 auto value=[&](unsigned index){uint64_t pos=uint64_t(index)*width;uint32_t code=0;for(unsigned bit=0;bit<width;bit++){auto p=pos+bit;code|=((read(o+h+p/8,1)>>(p%8))&1u)<<bit;}return signed32(uint32_t(x.base)+(code<<((5-scale)&31)));};auto v=value(a);if(a==z)return int32_t(v);auto w=value(z);auto factor=(int64_t(tick)-int64_t(ta)*2184)*1024/(int64_t(tz-ta)*2184);return int32_t(signed32(uint32_t(v+floorShift10(signed32(uint32_t((w-v)*factor))))));}
};
}

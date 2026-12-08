#pragma once
#include "refpack.hpp"
#include <array>
#include <map>
#include <functional>
namespace wcw {
using Bytes=std::vector<std::uint8_t>;
struct Reader {
    std::span<const std::uint8_t> b; std::size_t p=0;
    unsigned take(){if(p>=b.size()) throw std::runtime_error("Truncated input"); return b[p++];}
    unsigned be(unsigned n){unsigned v=0;while(n--)v=(v<<8)|take();return v;}
};
inline Bytes decode_bpe(std::span<const std::uint8_t> b) {
    if(b.size()<2 || (b[0]!=0x46 && b[0]!=0x47)||b[1]!=0xfb) throw std::runtime_error("BPE signature");
    Reader r{b,b[0]==0x47?5u:2u};
    auto size=r.be(3),esc=r.take(),count=r.take();
    std::array<int,256> left,right; left.fill(-1);right.fill(-1);
    for(unsigned i=0;i<count;++i){auto s=r.take(),a=r.take(),c=r.take();if(s==esc||left[s]>=0)throw std::runtime_error("BPE dictionary");left[s]=a;right[s]=c;}
    Bytes out;out.reserve(size);std::array<bool,256> active{};
    auto emit=[&](unsigned s){if(out.size()>=size)throw std::runtime_error("BPE overflow");out.push_back(static_cast<std::uint8_t>(s));};
    std::function<void(unsigned)> expand=[&](unsigned s){
        if(s==esc||active[s])throw std::runtime_error("Invalid BPE dictionary");
        if(left[s]<0){emit(s);return;}
        active[s]=true;expand(left[s]);expand(right[s]);active[s]=false;
    };
    while(r.p<b.size()){auto s=r.take();if(s==esc){s=r.take();if(!s){if(out.size()!=size)throw std::runtime_error("BPE size");return out;}emit(s);}else expand(s);}
    throw std::runtime_error("Missing BPE terminator");
}
inline Bytes decode_rle(std::span<const std::uint8_t> b) {
    if(b.size()<2||b[0]!=0x4a||(b[1]!=0x31&&b[1]!=0xfb))throw std::runtime_error("RLE signature");
    Reader r{b,2};auto size=r.be(b[1]==0x31?2:3);Bytes out;out.reserve(size);unsigned repeat=0;
    while(out.size()<size){
        auto cmd=r.take(),kind=cmd>>6,n=cmd&63;
        if(!n||n>size-out.size())throw std::runtime_error("RLE count");
        if(!kind){while(n--)out.push_back(static_cast<std::uint8_t>(r.take()));}
        else if(kind<3){if(kind==1)repeat=r.take();out.insert(out.end(),n,static_cast<std::uint8_t>(repeat));}
        else {auto first=r.take();out.push_back(static_cast<std::uint8_t>(first));unsigned packed=0;
            for(unsigned i=0;i<n-1;++i){if(!(i&1))packed=r.take();out.push_back(static_cast<std::uint8_t>((first&240)|((i&1)?packed&15:packed>>4)));}}
    }return out;
}
inline Bytes decode_huffman(std::span<const std::uint8_t> b) {
    if(b.size()<2||b[0]<0x30||b[0]>0x35||b[1]!=0xfb)throw std::runtime_error("Huffman signature");
    Reader r{b,(b[0]&1)?5u:2u};auto size=r.be(3),esc=r.take();std::size_t pos=r.p*8;
    auto read=[&](unsigned n){std::uint64_t v=0;while(n--){if(pos/8>=b.size())throw std::runtime_error("Truncated bits");v=(v<<1)|((b[pos/8]>>(7-pos%8))&1);++pos;}return v;};
    auto integer=[&](){unsigned w=2;while(!read(1)){if(++w>32)throw std::runtime_error("Integer overflow");}return read(w)+(std::uint64_t{1}<<w)-4;};
    std::vector<unsigned> counts,symbols;unsigned slots=1,total=0;
    while(slots){auto n=integer();if(n>slots*2||counts.size()>=16||n>256-total)throw std::runtime_error("Invalid tree");slots=slots*2-static_cast<unsigned>(n);total+=static_cast<unsigned>(n);counts.push_back(static_cast<unsigned>(n));}
    std::array<bool,256> used{};unsigned d=255;
    for(unsigned i=0;i<total;++i){auto n=integer()+1;if(n>256-i)throw std::runtime_error("Invalid rank");while(n){d=(d+1)&255;if(!used[d])--n;}used[d]=true;symbols.push_back(d);}
    std::map<std::pair<unsigned,unsigned>,unsigned> table;unsigned code=0,idx=0;
    for(unsigned w=1;w<=counts.size();++w){code<<=1;for(unsigned j=0;j<counts[w-1];++j)table[{w,code++}]=symbols[idx++];}
    Bytes out;out.reserve(size);
    for(;;){code=0;bool found=false;for(unsigned w=1;w<=counts.size();++w){code=code*2+static_cast<unsigned>(read(1));auto it=table.find({w,code});if(it!=table.end()){d=it->second;found=true;break;}}if(!found)throw std::runtime_error("Invalid code");
        std::uint64_t n=1;if(d==esc){n=integer();if(!n){if(read(1))break;d=static_cast<unsigned>(read(8));n=1;}else{if(out.empty())throw std::runtime_error("Repeat before output");d=out.back();}}
        if(n>size-out.size())throw std::runtime_error("Huffman overflow");out.insert(out.end(),static_cast<std::size_t>(n),static_cast<std::uint8_t>(d));}
    if(out.size()!=size)throw std::runtime_error("Huffman size");
    unsigned x=0,y=0;for(auto& v:out){x=(x+v)&255;y=(y+x)&255;if((b[0]&0xfe)==0x32)v=static_cast<std::uint8_t>(x);if((b[0]&0xfe)==0x34)v=static_cast<std::uint8_t>(y);}return out;
}
}

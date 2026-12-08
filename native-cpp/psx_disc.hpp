#pragma once
#include "resource_core.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <cctype>
namespace wcw {
class PSXDisc {
    std::filesystem::path path_;
    std::uint64_t start_=0,sectors_=0;
    unsigned stride_=2352;
    static std::string upper(std::string s){for(auto& c:s)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));return s;}
    static std::uint32_t le(std::span<const std::uint8_t> b,unsigned p){
        if(p>b.size()||b.size()-p<4)throw std::runtime_error("Truncated ISO field");
        std::uint32_t v=0;for(unsigned i=0;i<4;++i)v|=std::uint32_t(b[p+i])<<(8*i);return v;
    }
    static Bytes raw(std::ifstream& f,std::uint64_t offset,std::size_t size){
        Bytes b(size);f.clear();f.seekg(static_cast<std::streamoff>(offset));
        if(!f.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(size)))throw std::runtime_error("Truncated disc read");
        return b;
    }
    Bytes sector(std::ifstream& f,std::uint64_t lba) const {
        if(lba>=sectors_)throw std::runtime_error("Sector outside image");
        auto b=raw(f,(start_+lba)*stride_,stride_);
        if(stride_==2048)return b;
        if(b[0]||b[11]||!std::all_of(b.begin()+1,b.begin()+11,[](auto v){return v==255;}))throw std::runtime_error("Invalid raw sector");
        if(b[15]==1)return Bytes(b.begin()+16,b.begin()+2064);
        if(b[15]==2&&std::equal(b.begin()+16,b.begin()+20,b.begin()+20)&&!(b[18]&32))return Bytes(b.begin()+24,b.begin()+2072);
        throw std::runtime_error("Unsupported data sector");
    }
    Bytes extent(std::ifstream& f,std::uint64_t lba,std::uint64_t size) const {
        auto count=(size+2047)/2048;
        if(lba>sectors_||count>sectors_-lba||size>1024ull*1024*1024)throw std::runtime_error("Invalid extent");
        Bytes out;out.reserve(static_cast<std::size_t>(size));
        for(std::uint64_t i=0;i<count;++i){auto b=sector(f,lba+i);auto n=std::min<std::uint64_t>(2048,size-out.size());out.insert(out.end(),b.begin(),b.begin()+n);}
        return out;
    }
    void walk(std::ifstream& f,std::span<const std::uint8_t> rec,std::string prefix,std::set<std::uint32_t>& seen,unsigned depth){
        if(depth>64)throw std::runtime_error("ISO directory depth");
        auto lba=le(rec,2),size=le(rec,10);
        if(!seen.insert(lba).second)return;
        if(size>16*1024*1024)throw std::runtime_error("Directory too large");
        auto data=extent(f,lba,size);
        for(std::size_t i=0;i<data.size();){
            auto n=data[i];if(!n){i=(i/2048+1)*2048;continue;}
            if(n<34||n>data.size()-i)throw std::runtime_error("Invalid directory record");
            auto r=std::span<const std::uint8_t>(data).subspan(i,n);i+=n;
            if(r[32]+33u>r.size())throw std::runtime_error("Invalid ISO name");
            if(r[32]==1&&r[33]<=1)continue;
            std::string name(r.begin()+33,r.begin()+33+r[32]);name=upper(name.substr(0,name.find(';')));
            auto full=prefix+name;
            if(r[25]&2)walk(f,r,full+"/",seen,depth+1);
            else if(!(r[25]&128))entries[full]={le(r,2),le(r,10)};
        }
    }
public:
    struct Entry{std::uint32_t lba,size;};
    std::map<std::string,Entry> entries;
    explicit PSXDisc(std::filesystem::path path){
        if(upper(path.extension().string())==".CUE"){
            std::ifstream cue(path);std::string line,mode;std::filesystem::path current;bool found=false;
            const std::regex file(R"cue(^\s*FILE\s+(?:"([^"]+)"|(\S+))\s+BINARY)cue",std::regex::icase),
                track(R"(^\s*TRACK\s+\d+\s+(\S+))",std::regex::icase),
                index(R"(^\s*INDEX\s+01\s+(\d+):(\d+):(\d+))",std::regex::icase);
            while(std::getline(cue,line)){
                if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
                std::smatch m;
                if(std::regex_search(line,m,file))current=path.parent_path()/std::filesystem::u8path(m[1].matched?m[1].str():m[2].str());
                if(std::regex_search(line,m,track))mode=upper(m[1].str());
                if(std::regex_search(line,m,index)&&!current.empty()&&(mode=="MODE1/2352"||mode=="MODE2/2352"||mode=="MODE1/2048")){
                    start_=(std::stoull(m[1].str())*60+std::stoull(m[2].str()))*75+std::stoull(m[3].str());
                    stride_=mode=="MODE1/2048"?2048:2352;path=current;found=true;break;
                }
            }if(!found)throw std::runtime_error("No supported CUE data track");
        }
        auto ext=upper(path.extension().string());if(ext!=".BIN"&&ext!=".ISO")throw std::runtime_error("Select BIN ISO or CUE");
        path_=path;std::ifstream f(path_,std::ios::binary);
        if(!f)throw std::runtime_error("Cannot open disc");
        const Bytes sig{1,'C','D','0','0','1',1};
        auto size=std::filesystem::file_size(path_);
        if(!start_&&size>=16*2048+7&&raw(f,16*2048,7)==sig)stride_=2048;
        if(start_>size/stride_)throw std::runtime_error("Invalid track start");
        sectors_=size/stride_-start_;
        auto p=sector(f,16);if(!std::equal(sig.begin(),sig.end(),p.begin()))throw std::runtime_error("ISO primary descriptor not found");
        std::set<std::uint32_t> seen;walk(f,std::span<const std::uint8_t>(p).subspan(156,34),"",seen,0);
        if(std::none_of(entries.begin(),entries.end(),[](const auto& e){auto p=e.first.find_last_of('/');return e.first.substr(p==std::string::npos?0:p+1)=="SLUS_012.74";}))throw std::runtime_error("WCW US executable not found");
    }
    Bytes read(const std::string& name) const {
        auto e=entries.at(name);std::ifstream f(path_,std::ios::binary);
        if(stride_==2352&&upper(name).ends_with(".XA")){
            auto count=(std::uint64_t(e.size)+2047)/2048;
            if(e.lba>sectors_||count>sectors_-e.lba||count*2352>1024ull*1024*1024)throw std::runtime_error("Invalid XA extent");
            return raw(f,(start_+e.lba)*2352,static_cast<std::size_t>(count*2352));
        }return extent(f,e.lba,e.size);
    }
};
}

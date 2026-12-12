#include "resource_export.hpp"
#include <iostream>
#include <chrono>
#include <iterator>

namespace fs=std::filesystem;
using namespace wcw;
static void check(bool ok){
    if(!ok)throw std::runtime_error("SHPP verification failed");
}
static Bytes read_file(const fs::path& path){
    std::ifstream f(path,std::ios::binary);
    if(!f)throw std::runtime_error("Missing "+path.string());
    return Bytes(std::istreambuf_iterator<char>(f),{});
}
static void verify(const fs::path& dir){
    auto original=read_file(dir/"original.bin");
    auto offsets=shpp_offsets(original);
    auto rebuilt=read_file(dir/"directory.bin");
    for(std::size_t i=0;i+1<offsets.size();++i){
        check(rebuilt.size()==offsets[i]);
        auto p=16+8*i;
        std::string name(original.begin()+p,original.begin()+p+4);
        while(!name.empty()&&name.back()==0)name.pop_back();
        auto child=dir/(std::to_string(i)+"_"+safe_component(name));
        auto append=[&](const char* file){
            auto data=read_file(child/file);
            rebuilt.insert(rebuilt.end(),data.begin(),data.end());
        };
        append("image_header.bin");
        auto pixels=read_file(child/"pixels.bin");
        auto mode=original[offsets[i]];
        if(mode&128){
            auto stream=read_file(child/"pixels.refpack");
            auto decoded=decode_refpack(stream);
            check(decoded.consumed==stream.size()&&decoded.bytes==pixels);
            rebuilt.insert(rebuilt.end(),stream.begin(),stream.end());
            append("alignment.pad");
        }else rebuilt.insert(rebuilt.end(),pixels.begin(),pixels.end());
        if(mode!=0x42){
            append("palette_header.bin");
            append("palette.pal");
        }else check(!fs::exists(child/"palette.pal"));
        if(rebuilt.size()<offsets[i+1])append("name_record.bin");
        check(read_file(child/"texture.png")==encode_png(decode_shpp(original,static_cast<unsigned>(i))));
    }
    check(rebuilt==original);
}

static void test(){
    // Duplicate labels, padded 4-bit indices, 8-bit RefPack with a nonzero
    // alignment byte and linked name, and a direct-colour zero-extent image.
    Bytes b{'S','H','P','P',0,0,0,0,3,0,0,0,'G','I','M','X'};
    b.resize(48,0xab);
    auto put=[&](unsigned at,std::size_t value){
        for(unsigned j=0;j<4;++j)b[at+j]=static_cast<std::uint8_t>(value>>(8*j));
    };
    auto entry=[&](unsigned index,unsigned mode,unsigned extent){
        put(16+8*index,0x41412f41);
        put(20+8*index,b.size());
        b.insert(b.end(),{static_cast<std::uint8_t>(mode),static_cast<std::uint8_t>(extent),0,0,1,0,1,0});
        b.resize(b.size()+8);
    };
    entry(0,0x40,32);
    b.resize(b.size()+16,0xf1);
    b.insert(b.end(),{0x23,0,0,0,16,0,1,0,16,0,0,0,0,0,0xf0,0});
    b.resize(b.size()+32,0xff);
    entry(1,0xc1,32);
    b.insert(b.end(),{0x10,0xfb,0,0,2,0xfe,1,0});
    b.resize(b.size()+8,0xaa);
    b.insert(b.end(),{0x23,0x10,2,0,0,1,1,0,0,1,0,0,0,0,0xf0,0});
    b.resize(b.size()+512,0x80);
    b.insert(b.end(),{0x70,0,0,0,'T'});
    b.resize(b.size()+11);
    entry(2,0x42,0);
    b.insert(b.end(),{31,0});
    put(4,b.size());
    TraversalBudget budget;
    auto tree=resource_tree("sample.psh",b,budget);
    check(tree.children.size()==3&&tree.children[0].name=="A/AA");
    check(decode_shpp(b,2).pixels.at(0)==Pixel{255,0,0,255});
    auto dir=fs::temp_directory_path()/("wcw_shpp_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    export_resource_tree(tree,dir);
    verify(dir);
    fs::remove_all(dir);
    b[48]=0x55;
    b[128+32]=0;
    auto bad=resource_tree("unknown.psh",b,budget);
    check(!bad.children.at(0).error.empty()&&!bad.children.at(1).error.empty());
    check(bad.children[0].original.size()==80&&bad.children[2].error.empty());
    put(28,48);
    check(!resource_tree("invalid.psh",b,budget).error.empty());
}
int main(int argc,char** argv){
    try{
        if(argc==1)test();
        for(int i=1;i<argc;++i)verify(argv[i]);
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}

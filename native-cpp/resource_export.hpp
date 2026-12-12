#pragma once
#include "resource_tree.hpp"
#include "png_core.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
namespace wcw {
inline std::string safe_component(const std::string& name) {
    std::string out;
    constexpr char hex[]="0123456789ABCDEF";
    for(unsigned char c:name) {
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-')out+=static_cast<char>(c);
        else {out+='%';out+=hex[c>>4];out+=hex[c&15];}
    }
    if(out.size()>100)out.resize(100);
    return out.empty()?"unnamed":out;
}
inline void write_payload(const std::filesystem::path& p,const Bytes& bytes) {
    if(std::filesystem::exists(std::filesystem::symlink_status(p)))throw std::runtime_error("Destination exists");
    std::ofstream f(p,std::ios::binary);
    if(!f)throw std::runtime_error("Cannot create payload");
    if(!bytes.empty())f.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    f.close();if(!f)throw std::runtime_error("Payload write failed");
}
inline void export_shpp_texture(const ResourceNode& node,const std::filesystem::path& dir){
    const auto& b=node.original;
    auto t=shpp_texture(b);
    auto part=[&](const char* name,std::size_t first,std::size_t end){
        write_payload(dir/name,Bytes(b.begin()+first,b.begin()+end));
    };
    part("image_header.bin",0,16);
    write_payload(dir/"pixels.bin",t.pixels);
    if(t.mode&128){
        part("pixels.refpack",16,16+t.consumed);
        part("alignment.pad",16+t.consumed,t.extent);
    }
    if(t.colors){
        part("palette_header.bin",t.extent,t.extent+16);
        part("palette.pal",t.extent+16,t.tail);
    }
    if(t.tail<b.size())part("name_record.bin",t.tail,b.size());
    write_payload(dir/"texture.png",encode_png(t.preview(b)));
    std::ostringstream json;
    json<<"{\n  \"index\": "<<node.shpp_index<<", \"offset\": "<<node.shpp_offset
        <<", \"size\": "<<b.size()<<",\n  \"label_percent_encoded\": \""<<safe_component(node.name)
        <<"\", \"mode\": "<<t.mode<<", \"compression\": \""<<(t.mode&128?"RefPack":"raw")
        <<"\",\n  \"width\": "<<t.width<<", \"height\": "<<t.height<<", \"bpp\": "<<t.bpp
        <<", \"stride_bytes\": "<<t.stride<<",\n  \"colors\": "<<t.colors
        <<", \"image_extent\": "<<t.extent<<", \"pixel_bytes\": "<<t.pixels.size()
        <<", \"stored_bytes\": "<<t.consumed<<",\n  \"alignment_bytes\": "<<t.extent-16-t.consumed
        <<", \"name_record_bytes\": "<<b.size()-t.tail<<"\n}\n";
    auto text=json.str();
    write_payload(dir/"metadata.json",Bytes(text.begin(),text.end()));
}
inline void export_node(const ResourceNode& node,const std::filesystem::path& dir) {
    if(!std::filesystem::create_directory(dir))throw std::runtime_error("Resource directory exists");
    write_payload(dir/"original.bin",node.original);
    std::ofstream meta(dir/"metadata.txt",std::ios::binary);
    meta<<"name="<<std::quoted(node.name)<<"\nmethod="<<std::quoted(node.method)<<"\nprovisional="<<node.provisional<<"\nsize="<<node.original.size()<<"\nerror="<<std::quoted(node.error)<<"\n";
    meta.close();if(!meta)throw std::runtime_error("Metadata write failed");
    if(node.shpp_offset&&node.error.empty())export_shpp_texture(node,dir);
    if(node.method=="SHPP"&&!node.children.empty())
        write_payload(dir/"directory.bin",Bytes(node.original.begin(),node.original.begin()+node.children.front().shpp_offset));
    for(std::size_t i=0;i<node.children.size();++i){
        const auto& child=node.children[i];
        export_node(child,dir/(std::to_string(i)+"_"+safe_component(child.name)));
    }
}
inline void export_resource_tree(const ResourceNode& root,const std::filesystem::path& destination) {
    if(std::filesystem::exists(std::filesystem::symlink_status(destination)))throw std::runtime_error("Choose a new extraction directory");
    export_node(root,destination);
}
}

#pragma once
#include "resource_tree.hpp"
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
inline void export_node(const ResourceNode& node,const std::filesystem::path& dir) {
    if(!std::filesystem::create_directory(dir))throw std::runtime_error("Resource directory exists");
    write_payload(dir/"original.bin",node.original);
    std::ofstream meta(dir/"metadata.txt",std::ios::binary);
    meta<<"name="<<std::quoted(node.name)<<"\nmethod="<<std::quoted(node.method)<<"\nprovisional="<<node.provisional<<"\nsize="<<node.original.size()<<"\nerror="<<std::quoted(node.error)<<"\n";
    meta.close();if(!meta)throw std::runtime_error("Metadata write failed");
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

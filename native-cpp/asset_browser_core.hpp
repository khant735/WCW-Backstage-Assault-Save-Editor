#pragma once
#include "roster_resources.hpp"
#include "font_core.hpp"
#include "resource_tree.hpp"
namespace wcw {
inline Image asset_preview(std::span<const std::uint8_t> source,unsigned index=0,unsigned palette=0){
    auto b=RosterResources::decoded(source);
    auto tag=[&](std::size_t p,const char* s){return p<=b.size()&&b.size()-p>=4&&std::equal(s,s+4,b.begin()+p);};
    if(b.size()>=0x550&&tag(0x310,"SHPP"))return index?pup_mask(b,index):render_pup(b);
    if(tag(0,"FNTP"))return font_preview(decode_fntp(b),index);
    if(tag(0,"SHPP"))return decode_shpp(b,index);
    if(b.size()>=4&&tex_le(b,0,4)==16)return decode_tim(b,palette);
    throw std::runtime_error("Unsupported texture signature");
}
class AssetBrowser {
    const PSXDisc& disc;
    std::optional<ResourceNode> root;
    std::vector<std::size_t> location;
public:
    explicit AssetBrowser(const PSXDisc& d):disc(d){}
    std::vector<std::string> files()const{
        std::vector<std::string> out;for(auto& [name,e]:disc.entries)out.push_back(name);return out;
    }
    void open(const std::string& name){
        auto data=disc.read(name);TraversalBudget budget;
        auto next=resource_tree(name,data,budget);root=std::move(next);location.clear();
    }
    const ResourceNode& current()const{
        if(!root)throw std::runtime_error("No asset selected");
        auto p=&*root;for(auto i:location)p=&p->children.at(i);return *p;
    }
    void enter(std::size_t index){if(index>=current().children.size())throw std::runtime_error("Asset index");location.push_back(index);}
    bool up(){if(location.empty())return false;location.pop_back();return true;}
    Image preview(unsigned index=0,unsigned palette=0)const{
        const auto& node=current();
        if(node.shpp_offset)return shpp_texture(node.original).preview(node.original);
        return asset_preview(node.original,index,palette);
    }
    std::string path()const{
        if(!root)return {};auto p=&*root;std::string out=p->name;
        for(auto i:location){p=&p->children.at(i);out+="/["+std::to_string(i)+"] "+p->name;}return out;
    }
};
}

#pragma once
#include "pup_core.hpp"
#include <map>
#include <sstream>
#include <regex>
#include <functional>
namespace wcw {
struct Region {const char* name;int base;const char* order;};
inline constexpr Region regions_layout[]={
{"Head",0,"heads0 face_1 tatne0 faceh0 earri0 neckl2 masks0 pants0 ripma0 hair_1 blood0 headb0 glass0 bangs0"},
{"Hair",-1,"hair_0"},
{"Torso front",1,"abs__0 tatch0 tshir0 lgoch0 ripsh0 neckl0 neckt0 jacke0"},
{"Torso back",2,"abs__1 tatba0 tshir1 lgoch0 ripsh1 neckl1 neckt1 jacke1"},
{"Arm 1",3,"tatar0 armmi0 tshir2 ripsh2 armba0 elbwp0 glove0 jacke2"},
{"Arm 2",3,"tatar0 armmi1 tshir2 ripsh2 armba0 elbwp0 glove0 jacke2"},
{"Arm 3",4,"tatar1 armmi2 tshir3 ripsh3 armba1 elbwp1 glove1 jacke3"},
{"Arm 4",4,"tatar1 armmi3 tshir3 ripsh3 armba1 elbwp1 glove1 jacke3"},
{"Legs front",5,"tatle0 tatle0 pants0 pantp0 rippa0 rippa1 boots1 kneep0 kneep0 belts0 tshir4 jacke4"},
{"Legs back",6,"tatle1 tatle1 pants1 pantp1 lgobu0 boots2 kneep1 kneep1 belts1 tshir5 jacke5"},
{"Feet",7,"boots0 pants2 kneep2 kneep2"}};
using LayerSpan=std::pair<std::size_t,std::size_t>;
inline std::vector<LayerSpan> partition_costume_layers(const std::vector<std::string>& names,std::span<const std::uint8_t> preset){
    if(preset.size()!=246||names.size()>256)throw std::runtime_error("Costume inventory");
    const std::regex valid("[a-z_]{5}[0-9][0-9a-f]{2}\\.pup");
    for(auto& n:names)if(!std::regex_match(n,valid))throw std::runtime_error("Unexpected PUP name");
    using Matches=std::vector<std::vector<LayerSpan>>;
    std::map<LayerSpan,Matches> cache;
    std::function<Matches(std::size_t,std::size_t)> solve=[&](std::size_t region,std::size_t first)->Matches{
        if(region==std::size(regions_layout))return first==names.size()?Matches{std::vector<LayerSpan>{}}:Matches{};
        auto key=LayerSpan{region,first};if(cache.contains(key))return cache.at(key);
        std::istringstream in(regions_layout[region].order);std::vector<std::string> order;std::string token;while(in>>token)order.push_back(token);
        auto cursor=order.begin();Matches options;
        for(auto end=first;end<=names.size();++end){
            if(end>first){auto& n=names[end-1];auto family=n.substr(0,6);
                if(family.starts_with("tatar")&&region>=4&&region<=7&&std::stoul(n.substr(6,2),nullptr,16)!=preset[26+region%2])break;
                cursor=std::find(cursor,order.end(),family);if(cursor==order.end())break;++cursor;}
            for(auto tail:solve(region+1,end)){tail.insert(tail.begin(),{first,end});options.push_back(std::move(tail));if(options.size()==2)return cache[key]=options;}
        }return cache[key]=options;
    };
    auto matches=solve(0,0);if(matches.size()!=1)throw std::runtime_error("Missing or ambiguous costume layer order");return matches[0];
}
inline std::vector<Pixel> colour_parameters(std::span<const std::uint8_t> preset,int group){
    static const std::map<int,std::pair<unsigned,unsigned>> mapping={
    {2,{0x2c,2}},{3,{0x34,1}},{4,{0x38,2}},{5,{0x40,3}},{6,{0x4c,2}},{7,{0x54,1}},{9,{0x58,2}},{10,{0x60,2}},{11,{0x68,1}},{12,{0x6c,2}},{13,{0x74,2}},{14,{0x7c,3}},{15,{0x88,2}},{16,{0x90,2}},{18,{0x98,1}},{22,{0x9c,3}},{23,{0xa8,1}},{24,{0xac,1}},{25,{0xb0,2}},{26,{0xb8,1}},{27,{0xbc,1}},{28,{0xc0,3}},{29,{0xcc,2}},{30,{0xd4,2}},{34,{0xdc,1}},{35,{0xe0,1}},{36,{0xe4,1}},{37,{0xe8,1}},{38,{0xec,2}}};
    if(preset.size()!=246)throw std::runtime_error("Costume preset");
    auto [start,count]=mapping.at(group);std::vector<Pixel> out;
    for(unsigned i=0;i<count;++i){Pixel p{};std::copy_n(preset.begin()+start+4*i,4,p.begin());
        if(p==Pixel{0x94,0x10,0x10,0}||p==Pixel{0x29,0x52,0xd6,0x80}||p==Pixel{5,0x17,4,0})p={};out.push_back(p);}
    return out;
}
inline void composite_overlay(Image& base,const Image& layer){
    if(base.width!=layer.width||base.height!=layer.height||base.pixels.size()!=layer.pixels.size())throw std::runtime_error("Layer dimensions");
    for(std::size_t i=0;i<base.pixels.size();++i)if(layer.pixels[i][3])base.pixels[i]=layer.pixels[i];
}
}

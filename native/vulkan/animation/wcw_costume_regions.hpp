#pragma once
#include "wcw_pup_composite.hpp"
#include <string>
#include <sstream>
#include <regex>
#include <functional>
#include <cctype>
namespace wcw {
struct CostumeRegion {const char* name;int base;const char* order;};
inline constexpr std::array<CostumeRegion,11> costumeRegions{{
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
 {"Feet",7,"boots0 pants2 kneep2 kneep2"}
}};
using CostumeSpans=std::array<std::pair<size_t,size_t>,11>;
inline CostumeSpans partitionCostume(const std::vector<std::string>& paths,const std::vector<uint8_t>& preset){
 if(preset.size()!=246||paths.size()>256)throw std::invalid_argument("Costume inventory");
 std::vector<std::string> names;
 const std::regex pattern("[a-z_]{5}[0-9][0-9a-f]{2}\\.pup");
 for(auto name:paths){
  auto slash=name.rfind('/');if(slash!=std::string::npos)name.erase(0,slash+1);
  auto marker=name.find("] ");if(marker!=std::string::npos)name.erase(0,marker+2);
  for(auto& c:name)c=char(std::tolower(static_cast<unsigned char>(c)));
  if(!std::regex_match(name,pattern))throw std::invalid_argument("Unexpected PUP name");
  names.push_back(name);
 }
 std::array<std::vector<std::string>,11> orders;
 for(size_t r=0;r<11;++r){std::istringstream in(costumeRegions[r].order);std::string s;while(in>>s)orders[r].push_back(s);}
 struct State{int count=-1;size_t end=0;};
 std::vector<std::vector<State>> memo(12,std::vector<State>(names.size()+1));
 std::function<int(size_t,size_t)> solve=[&](size_t r,size_t first){
  auto& m=memo[r][first];if(m.count>=0)return m.count;
  if(r==11)return m.count=first==names.size()?1:0;
  m.count=0;size_t cursor=0;
  for(size_t end=first;end<=names.size();++end){
   if(end>first){
    const auto& name=names[end-1];auto family=name.substr(0,6);
    if(family.rfind("tatar",0)==0&&r>=4&&r<=7&&std::stoi(name.substr(6,2),nullptr,16)!=preset[26+r%2])break;
    auto it=std::find(orders[r].begin()+cursor,orders[r].end(),family);
    if(it==orders[r].end())break;
    cursor=size_t(it-orders[r].begin())+1;
   }
   int n=solve(r+1,end);if(n){m.end=end;m.count=std::min(2,m.count+n);}
   if(m.count==2)break;
  }
  return m.count;
 };
 if(solve(0,0)!=1)throw std::invalid_argument("Costume layer order missing or ambiguous");
 CostumeSpans out{};size_t first=0;
 for(size_t r=0;r<11;++r){size_t end=memo[r][first].end;out[r]={first,end};first=end;}
 return out;
}
}

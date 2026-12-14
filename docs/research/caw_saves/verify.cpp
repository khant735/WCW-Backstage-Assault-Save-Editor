#include "save_io.hpp"
#include "caw_core.hpp"
#include "appearance_core.hpp"
#include "moveset_core.hpp"
#include <iostream>
int main(int argc,char**argv){
 size_t count=0,slots=0;
 for(auto const&e:std::filesystem::recursive_directory_iterator(argv[1])){
  auto p=e.path(); if(p.extension()!=".sav")continue;
  auto s=wcw::load_save(p);auto m=p;m.replace_extension(".mcd");
  if(s!=wcw::load_save(m)||!wcw::checksums_valid(s))return 1;
  std::array<bool,64> seen{};
  for(int i=0;i<8;i++){
   auto v=wcw::caw_values(s,i);
   if(v.ident==255){if(v.other!=255)return 2;continue;}
   if(v.ident>=64||seen[v.ident]||v.other!=0||s[v.base+0x32]!=v.ident)return 3;
   seen[v.ident]=true;
   auto n=wcw::caw_names(s,i);if(n[0].empty()||n[0]!=n[1])return 4;
   auto mov=wcw::get_moveset(s,i);if(mov[0]!=255||mov[1]!=255)return 5;
   for(auto const&g:wcw::groups){
    auto x=s[v.base+g.selector];
    if(g.flag?x>10:x>=g.count)return 6;
   }
   if(s[v.base+0x174]==0)return 7;
   ++slots;
  }
  ++count;
 }
 std::cout<<"Verified "<<count<<" raw save / memory card pairs; "<<slots<<" occupied records, all C++ CRC16 and selector checks passed.\n";
}

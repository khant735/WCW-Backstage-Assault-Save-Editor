#include "texture_cache_policy.hpp"
#include <cstdio>
#include <stdexcept>
using namespace wcw;
static void require(bool ok){if(!ok)throw std::runtime_error("Cache policy regression");}
int main(){try{
 std::vector<CacheEntry> e={{1,512*MiB,1,0,true,0},{2,512*MiB,2,0,false,9},{3,512*MiB,3,0,false,2}};
 auto p=planAdmission(e,0,{4096*MiB,1536*MiB},1024*MiB,2);
 require(p.admitted&&p.evict==std::vector<uint64_t>{3});
 p=planAdmission(e,0,{4096*MiB,1536*MiB},1536*MiB,2);
 require(!p.admitted&&p.evict.empty());
 require(!planAdmission({},0,{1024*MiB,0},MiB,0).admitted);
 require(!planAdmission({},0,{8192*MiB,0},6145*MiB,0,8192*MiB).admitted);
 require(planAdmission({},0,{8192*MiB,0},4096*MiB,0,6144*MiB).admitted);
 require(!planAdmission({},0,{4096*MiB,3072*MiB},MiB,0).admitted);
 require(!planAdmission({{4,512*MiB,0,1,false,0}},0,{2048*MiB,1024*MiB},MiB,0).admitted);
 std::puts("PASS: cache policy regression tests");return 0;
 }catch(const std::exception& e){std::puts(e.what());return 1;}}

#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <set>
#include <algorithm>
namespace wcw {
struct V3OVertex {std::array<int16_t,3> local;uint8_t group;};
struct V3OPacket {
 uint8_t count;
 bool secondary;
 std::array<uint16_t,4> indices{};
 std::array<std::array<uint8_t,2>,4> uv{};
 std::array<std::array<uint8_t,3>,4> rgb{};
 uint16_t clut,tpage;
};
struct V3OLink {uint16_t source,companion;uint32_t weight;};
struct V3OModel {
 std::vector<V3OVertex> vertices;
 std::vector<V3OPacket> polygons;
 std::vector<V3OLink> links;
};
inline V3OModel decodeV3O(const std::vector<uint8_t>& d){
 auto require=[](bool ok){if(!ok)throw std::runtime_error("Invalid V3O layout");};
 auto u16=[&](size_t p)->uint16_t{require(p<=d.size()&&d.size()-p>=2);return uint16_t(d[p]|(uint16_t(d[p+1])<<8));};
 auto u32=[&](size_t p)->uint32_t{return uint32_t(u16(p))|(uint32_t(u16(p+2))<<16);};
 auto s16=[&](size_t p)->int16_t{int v=u16(p);return int16_t(v>=32768?v-65536:v);};
 require(d.size()>=56&&u16(0)==0x7130&&u16(2)==26);
 size_t nt=u16(4),nq=u16(6),nv=u16(8),nl=u16(10);
 size_t gd=u32(12),v=u32(16),norm=u32(20),idx=u32(24),t1=u32(28),t2=u32(32),q1=u32(36),q2=u32(40),links=u32(48),tail=u32(52);
 require(gd==56&&v==368&&v<=norm&&norm<=idx&&idx<=d.size()&&tail<=d.size()&&d.size()-tail==160);
 V3OModel out;
 for(size_t g=0;g<26;++g){
  size_t p=gd+12*g,n=u32(p),start=u32(p+4),end=g==25?norm:u32(p+16);
  require(start>=v&&start<=end&&end<=norm&&(end-start)%8==0&&n<=(end-start)/8);
  for(size_t j=0;j<n;++j){size_t k=start+8*j;require(u16(k+6)==0);out.vertices.push_back({{s16(k),s16(k+2),s16(k+4)},uint8_t(g)});}
 }
 require(out.vertices.size()==nv);
 size_t endidx=nq?q1:t1,endtri=nl?links:tail;
 require(idx<=endidx&&endidx<=d.size()&&(endidx-idx)%8==0&&(endidx-idx)/8>=nt+nq);
 size_t extra=(endidx-idx)/8-nt-nq;
 require(t1<=t2&&t2<=endtri&&endtri<=tail&&t2-t1==40*(nt+extra)&&endtri-t2==t2-t1);
 if(nq)require(q1<=q2&&q2<=t1&&q2-q1==52*nq&&t1-q2==q2-q1);
 else require(q1==0&&q2==0);
 auto packet=[&](size_t row,size_t p,unsigned count,bool secondary){
  V3OPacket x{};x.count=uint8_t(count);x.secondary=secondary;
  require(p<=d.size()&&d.size()-p>=4+12*count&&d[p+7]==(count==4?0x3c:0x34));
  x.clut=u16(p+14);x.tpage=u16(p+26);
  for(unsigned j=0;j<count;++j){
   auto id=u16(idx+8*row+2*j);
   if(!secondary){require(id%4==0);id/=4;}
   require(id<nv);x.indices[j]=id;
   size_t k=p+4+12*j;
   x.rgb[j]={d[k],d[k+1],d[k+2]};x.uv[j]={d[k+8],d[k+9]};
  }
  if(secondary)require(u16(idx+8*row+6)==0xcdcd);
  out.polygons.push_back(x);
 };
 for(size_t i=0;i<nq;++i)packet(i,q1+52*i,4,false);
 for(size_t i=0;i<nt+extra;++i)packet(nq+i,t1+40*i,3,i>=nt);
 // A link is {source vertex, companion vertex, 32-bit weight / 128}.
 // SLUS 8001AA08 initializes the companion in its own bind space.
 // 80044D70 uses both projected points and stores their blend at source.
 if(nl){
  require(links<=tail&&tail-links==8*nl);
  std::set<uint16_t> sources,companions;
  for(size_t i=0;i<nl;++i){
   auto p=links+i*8;auto a=u16(p),b=u16(p+2);auto w=u32(p+4);
   require(a<nv&&b<nv&&a!=b&&w<=128&&sources.insert(a).second&&companions.insert(b).second);
   out.links.push_back({a,b,w});
  }
  for(auto a:sources)require(!companions.contains(a));
 }
 return out;
}
}

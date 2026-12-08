#include "mesh_triangles.hpp"
int main(){
 std::istringstream in("mtllib body.mtl\nv 0 0 0\nv 2 0 0\nv 2 2 0\nv 1 1 0\nv 0 2 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt .5 .5\nvt 0 1\ng body\nusemtl skin\nf -5/1 -4/2 -3/3 -2/4 -1/5\n");
 auto m=wcw::read_obj(in);auto t=wcw::triangulate(m);
 if(t.size()!=3||m.faces[0].material!="skin"||m.faces[0].group!="body")return 1;
 double area=0;for(auto tri:t){auto a=m.vertices[tri.corners[0].vertex],b=m.vertices[tri.corners[1].vertex],c=m.vertices[tri.corners[2].vertex];double d=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);if(d<=0)return 2;area+=d;for(auto k:tri.corners)if(k.uv!=static_cast<long long>(k.vertex))return 3;}
 if(std::abs(area-6)>1e-9)return 4;
 std::istringstream mt("newmtl skin\nKd 1 .5 0\nmap_Kd atlas.png\n");auto mats=wcw::read_mtl(mt);if(mats.at("skin").texture!="atlas.png")return 5;
 try{std::istringstream bad("v 0 0 0\nf 1 2 3\n");wcw::read_obj(bad);return 6;}catch(const std::exception&){}
 return 0;
}

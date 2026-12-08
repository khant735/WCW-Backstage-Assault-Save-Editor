#pragma once
#include "mesh_core.hpp"
#include <algorithm>
#include <numeric>
namespace wcw {
struct MeshTriangle {std::array<MeshCorner,3> corners;size_t face;};
inline std::vector<MeshTriangle> triangulate(const Mesh& m){
    std::vector<MeshTriangle> out;
    for(size_t fi=0;fi<m.faces.size();++fi){
        const auto& f=m.faces[fi];auto n=f.corners.size();
        if(n<3||n>4096||out.size()+n-2>1000000)throw std::runtime_error("Triangle limit");
        for(auto c:f.corners)if(c.vertex>=m.vertices.size())throw std::runtime_error("Invalid vertex");
        if(n==3){out.push_back({{f.corners[0],f.corners[1],f.corners[2]},fi});continue;}
        std::array<double,3> normal{};
        for(size_t i=0;i<n;++i){auto a=m.vertices[f.corners[i].vertex],b=m.vertices[f.corners[(i+1)%n].vertex];for(int k=0;k<3;++k)normal[k]+=(a[(k+1)%3]-b[(k+1)%3])*(a[(k+2)%3]+b[(k+2)%3]);}
        int axis=0;for(int k=1;k<3;++k)if(std::abs(normal[k])>std::abs(normal[axis]))axis=k;
        std::vector<std::array<double,2>> p;for(auto c:f.corners){auto v=m.vertices[c.vertex];p.push_back({v[(axis+1)%3],v[(axis+2)%3]});}
        auto cross=[&](size_t a,size_t b,size_t c){return (p[b][0]-p[a][0])*(p[c][1]-p[a][1])-(p[b][1]-p[a][1])*(p[c][0]-p[a][0]);};
        double area=0;for(size_t i=1;i+1<n;++i)area+=cross(0,i,i+1);
        if(!std::isfinite(area)||area==0)throw std::runtime_error("Degenerate polygon");
        double sign=area>0?1:-1;
        std::vector<size_t> ids(n);std::iota(ids.begin(),ids.end(),0);
        while(ids.size()>3){
            bool found=false;
            for(size_t i=0;i<ids.size();++i){
                auto a=ids[(i+ids.size()-1)%ids.size()],b=ids[i],c=ids[(i+1)%ids.size()];
                if(sign*cross(a,b,c)<=0)continue;
                bool inside=false;for(auto d:ids)if(d!=a&&d!=b&&d!=c&&sign*cross(a,b,d)>=0&&sign*cross(b,c,d)>=0&&sign*cross(c,a,d)>=0){inside=true;break;}
                if(inside)continue;
                out.push_back({{f.corners[a],f.corners[b],f.corners[c]},fi});ids.erase(ids.begin()+i);found=true;break;
            }
            if(!found)throw std::runtime_error("Cannot triangulate polygon");
        }
        out.push_back({{f.corners[ids[0]],f.corners[ids[1]],f.corners[ids[2]]},fi});
    }return out;
}
}

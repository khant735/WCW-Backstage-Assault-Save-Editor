#pragma once
#include "mesh_core.hpp"
#include <algorithm>
#include <numbers>
namespace wcw {
inline std::array<float,16> camera_matrix(const std::vector<std::array<double,3>>& vertices,double yaw,double pitch,double zoom,double pan_x,double pan_y,double roll,bool flip_y,unsigned width,unsigned height){
    if(!width||!height||vertices.empty()||!std::isfinite(zoom)||zoom<=0)throw std::runtime_error("Invalid camera");
    double c=std::cos(yaw),s=std::sin(yaw),d=std::cos(pitch),e=std::sin(pitch),cr=std::cos(roll*std::numbers::pi/180),sr=std::sin(roll*std::numbers::pi/180);
    auto rotate=[&](std::array<double,3> v){auto [x,y,z]=v;if(flip_y)y=-y;double a=x*c+z*s,b=-x*s+z*c;x=a;z=b;a=y*d-z*e;b=y*e+z*d;y=a;z=b;return std::array<double,3>{x*cr-y*sr,x*sr+y*cr,z};};
    double lo=rotate(vertices.front())[2],hi=lo;
    for(auto v:vertices){double z=rotate(v)[2];lo=std::min(lo,z);hi=std::max(hi,z);}
    double span=std::max(hi-lo,1e-6),scale=std::min(width,height)*.85*zoom;
    std::array<float,16> out{};
    for(int i=0;i<3;++i){std::array<double,3> axis{};axis[i]=1;auto [x,y,z]=rotate(axis);out[i*4]=float(2*x*scale/width);out[i*4+1]=float(-2*y*scale/height);out[i*4+2]=float(-.98*z/span);}
    out[12]=float(2*pan_x/width);out[13]=float(2*pan_y/height);out[14]=float(.01+.98*hi/span);out[15]=1;
    for(auto v:out)if(!std::isfinite(v))throw std::runtime_error("Nonfinite camera matrix");
    return out;
}
}

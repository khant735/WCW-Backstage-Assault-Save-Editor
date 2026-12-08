#pragma once
#include <array>
#include <vector>
#include <string>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <cmath>
#include <map>
namespace wcw {
struct MeshCorner {size_t vertex; long long uv=-1,normal=-1;};
struct MeshFace {std::vector<MeshCorner> corners;std::string group,material;};
struct Mesh {
    std::vector<std::array<double,3>> vertices,normals;
    std::vector<std::array<double,2>> uv;
    std::vector<MeshFace> faces;
    std::vector<std::string> libraries;
};
inline size_t obj_index(const std::string& s,size_t count){
    size_t used=0;auto i=std::stoll(s,&used);
    if(used!=s.size()||i==0||count>10000000)throw std::runtime_error("Invalid OBJ index");
    auto n=i>0?i-1:static_cast<long long>(count)+i;
    if(n<0||static_cast<size_t>(n)>=count)throw std::runtime_error("OBJ index outside array");
    return static_cast<size_t>(n);
}
inline std::string obj_tail(std::istream& in){std::string s;std::getline(in>>std::ws,s);auto p=s.find_last_not_of(" \t\r");return p==std::string::npos?"":s.substr(0,p+1);}
inline Mesh read_obj(std::istream& in){
    Mesh m;std::string line,group="default",material;
    while(std::getline(in,line)){
        if(line.size()>1048576)throw std::runtime_error("OBJ line too long");
        auto comment=line.find('#');if(comment!=std::string::npos)line.resize(comment);
        std::istringstream row(line);std::string key;row>>key;
        if(key=="v"||key=="vn"){std::array<double,3> v{};for(auto& x:v)if(!(row>>x)||!std::isfinite(x))throw std::runtime_error("Invalid OBJ vector");(key=="v"?m.vertices:m.normals).push_back(v);}
        else if(key=="vt"){std::array<double,2> v{};for(auto& x:v)if(!(row>>x)||!std::isfinite(x))throw std::runtime_error("Invalid OBJ UV");m.uv.push_back(v);}
        else if(key=="g"||key=="o")group=obj_tail(row);
        else if(key=="usemtl")material=obj_tail(row);
        else if(key=="mtllib"){auto name=obj_tail(row);if(!name.empty())m.libraries.push_back(name);}
        else if(key=="f"){
            MeshFace f{{},group,material};std::string token;
            while(row>>token){
                auto a=token.find('/'),b=a==std::string::npos?a:token.find('/',a+1);
                MeshCorner c{obj_index(token.substr(0,a),m.vertices.size())};
                if(a!=std::string::npos){auto t=token.substr(a+1,b==std::string::npos?b:b-a-1);if(!t.empty())c.uv=static_cast<long long>(obj_index(t,m.uv.size()));}
                if(b!=std::string::npos){auto t=token.substr(b+1);if(!t.empty())c.normal=static_cast<long long>(obj_index(t,m.normals.size()));}
                f.corners.push_back(c);if(f.corners.size()>4096)throw std::runtime_error("OBJ polygon too large");
            }
            if(f.corners.size()<3)throw std::runtime_error("Invalid OBJ face");m.faces.push_back(std::move(f));
        }
        if(m.vertices.size()>1000000||m.normals.size()>3000000||m.uv.size()>3000000||m.faces.size()>1000000)throw std::runtime_error("OBJ exceeds limits");
    }
    if(m.vertices.empty()||m.faces.empty())throw std::runtime_error("Empty OBJ mesh");return m;
}
inline Mesh load_obj(const std::filesystem::path& path){std::ifstream f(path);if(!f)throw std::runtime_error("Cannot open OBJ");return read_obj(f);}
struct MeshMaterial {std::array<double,3> diffuse{1,1,1};std::string texture;};
inline std::map<std::string,MeshMaterial> read_mtl(std::istream& in){
    std::map<std::string,MeshMaterial> result;std::string line,name;
    while(std::getline(in,line)){auto p=line.find('#');if(p!=std::string::npos)line.resize(p);std::istringstream row(line);std::string key;row>>key;
        if(key=="newmtl"){name=obj_tail(row);if(name.empty())throw std::runtime_error("Empty material name");result.try_emplace(name);}
        else if(!name.empty()&&key=="Kd"){for(auto& v:result.at(name).diffuse)if(!(row>>v)||!std::isfinite(v))throw std::runtime_error("Invalid material colour");}
        else if(!name.empty()&&key=="map_Kd"){auto t=obj_tail(row);if(!t.empty()&&t[0]=='-')throw std::runtime_error("MTL texture options not supported");result.at(name).texture=t;}
    }return result;
}
}

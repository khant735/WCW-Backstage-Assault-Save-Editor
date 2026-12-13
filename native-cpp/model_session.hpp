#pragma once
#include "mesh_atlas.hpp"
#include "wic_texture.hpp"
#include <functional>
#include <optional>
namespace wcw {
struct ModelSession {
    Mesh mesh;
    std::map<std::string,MeshMaterial> materials;
    std::map<std::string,Image> textures;
    std::function<std::vector<std::array<double,3>>(uint32_t)> pose_vertices;
    uint32_t animation_ticks{};
    std::optional<std::array<std::array<double,3>,2>> animation_bounds;
    std::string animation_label;
    std::function<std::wstring(uint32_t)> animation_diagnostic;
};
inline ModelSession load_model_session(const std::filesystem::path& path){
    ModelSession session;session.mesh=load_obj(path);
    std::map<std::string,std::filesystem::path> origins;
    for(const auto& name:session.mesh.libraries){
        auto library=path.parent_path()/std::filesystem::u8path(name);
        std::ifstream stream(library);if(!stream)throw std::runtime_error("Cannot open referenced MTL");
        for(auto& [key,material]:read_mtl(stream)){session.materials[key]=material;origins[key]=library.parent_path();}
    }
    std::uint64_t pixels=0;
    for(const auto& face:session.mesh.faces){
        if(session.textures.contains(face.material))continue;
        auto it=session.materials.find(face.material);
        if(it==session.materials.end()){
            if(!face.material.empty())throw std::runtime_error("Undefined OBJ material");
            continue;
        }
        if(it->second.texture.empty())continue;
        auto im=load_external_texture(origins.at(face.material)/std::filesystem::u8path(it->second.texture));
        pixels+=std::uint64_t(im.width)*im.height;
        if(pixels>64u*1024u*1024u)throw std::runtime_error("Model textures exceed memory budget");
        session.textures.emplace(face.material,std::move(im));
    }
    return session;
}
inline VulkanMesh prepare_model(const ModelSession& session,bool repeat=false){
    return make_vulkan_mesh(session.mesh,session.textures,repeat);
}
}

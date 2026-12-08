#include "mesh_atlas.hpp"
#include "vulkan_camera.hpp"
#include "png_core.hpp"
#ifdef _WIN32
#include "model_session.hpp"
#include "vulkan_transport.hpp"
#endif
int main(){
 std::istringstream in("v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nusemtl skin\nf 1/1 2/2 3/3\n");
 auto m=wcw::read_obj(in);auto camera=wcw::camera_matrix(m.vertices,0,0,1,0,0,0,false,512,512);if(std::abs(camera[0]-1.7f)>1e-6f||std::abs(camera[5]+1.7f)>1e-6f||camera[15]!=1)return 7;
 wcw::Image im{2,2,{{255,0,0,255},{0,255,0,255},{0,0,255,255},{0,0,0,0}}};
 auto v=wcw::make_vulkan_mesh(m,{{"skin",im}});
 if(v.payload.size()!=156||v.payload[3]!='2'||wcw::tex_le(v.payload,4,4)!=1||wcw::tex_le(v.payload,8,4)!=3)return 1;
 auto s=v.atlas.slots.at("skin");auto& a=v.atlas.image;
 if(a.width!=256||a.pixels[(s.y-1)*a.width+s.x-1]!=im.pixels[0]||a.pixels[(s.y+2)*a.width+s.x+2]!=im.pixels[3])return 2;
 auto png=wcw::encode_png(im);if(png.size()<60||png[0]!=137)return 3;
#ifdef _WIN32
 wchar_t dir[MAX_PATH]{},name[MAX_PATH]{};
 if(!GetTempPathW(MAX_PATH,dir)||!GetTempFileNameW(dir,L"wcw",0,name))return 4;
 struct Cleanup{const wchar_t* path;~Cleanup(){DeleteFileW(path);}} cleanup{name};
 {std::ofstream f(std::filesystem::path(name),std::ios::binary|std::ios::trunc);f.write(reinterpret_cast<const char*>(png.data()),png.size());if(!f)return 5;}
 auto decoded=wcw::load_external_texture(name);if(decoded.width!=im.width||decoded.height!=im.height||decoded.pixels!=im.pixels)return 6;
#endif
 return 0;
}

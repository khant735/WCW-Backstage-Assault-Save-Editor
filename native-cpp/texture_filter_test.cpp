#include "../native/vulkan/texture_filter.hpp"
#include "viewer_controls.hpp"
#include <iostream>
#include <string>
using namespace wcw;
int main(){
 static_assert(viewer_tool_command(2)==905&&viewer_tool_command(3)==906);
 static_assert(viewer_tool_command(4)==904&&viewer_tool_command(5)==901);
 static_assert(viewer_tool_command(6)==902&&viewer_tool_command(11)==907);
 static_assert(viewer_tool_command(1)==0&&viewer_tool_command(7)==0&&viewer_tool_command(8)==0&&viewer_tool_command(9)==0&&viewer_tool_command(10)==0&&viewer_tool_command(12)==0);
 static_assert([]{for(auto a:viewer_tools)for(auto b:viewer_tools)if(a.function_key!=b.function_key&&a.command==b.command)return false;return true;}());
 static_assert(texture_filter_flags(false,TextureFilter::Nearest)==0);
 static_assert(texture_filter_flags(true,TextureFilter::Nearest)==1);
 static_assert(texture_filter_flags(false,TextureFilter::Bilinear)==2);
 static_assert(texture_filter_flags(true,TextureFilter::Bilinear)==3);
 static_assert(texture_filter_flags(false,TextureFilter::Bicubic)==4);
 static_assert(texture_filter_flags(true,TextureFilter::Bicubic)==5);
 constexpr auto n=TextureFilter::Nearest,b=TextureFilter::Bilinear,c=TextureFilter::Bicubic;
 static_assert(next_texture_filter(n)==b&&next_texture_filter(b)==c&&next_texture_filter(c)==n);
 for(unsigned i=0;i<3;++i)
   if(unsigned(texture_filter_from(i))!=i||std::wstring(texture_filter_name(texture_filter_from(i)))==L"Unknown")return 1;
 try{texture_filter_from(3);return 2;}catch(const std::invalid_argument&){}
 std::cout<<"Texture filter mode, picking flag and unique viewer tool shortcuts passed\n";
}

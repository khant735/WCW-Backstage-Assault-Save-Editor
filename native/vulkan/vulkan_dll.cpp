#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#endif
#include "candidate_mesh.hpp"
#include "animated_pose.hpp"
#include "mesh_optimization.hpp"
#include "mesh_pipeline.hpp"
#include "mesh_texture_binding.hpp"
#include "frame_readback.hpp"
#include "swapchain_target.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <cmath>
#include <chrono>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
struct Context {
 VkSurfaceKHR surface{};
 VkInstance instance{};VkDevice device{};VkPhysicalDevice gpu{};VkQueue queue{};VkCommandPool pool{};uint32_t family{};
 static void check(VkResult r){if(r!=VK_SUCCESS)throw std::runtime_error("Vulkan error "+std::to_string(int(r)));}
 ~Context(){if(device){vkDeviceWaitIdle(device);if(pool)vkDestroyCommandPool(device,pool,nullptr);vkDestroyDevice(device,nullptr);}if(surface)vkDestroySurfaceKHR(instance,surface,nullptr);if(instance)vkDestroyInstance(instance,nullptr);}
 void init(void* window=nullptr){
 VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.apiVersion=VK_API_VERSION_1_1;
 VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ci.pApplicationInfo=&app;
#ifdef _WIN32
 const char* extensions[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
 if(window){ci.enabledExtensionCount=2;ci.ppEnabledExtensionNames=extensions;}
#else
 if(window)throw std::runtime_error("Win32 surface unavailable");
#endif
 check(vkCreateInstance(&ci,nullptr,&instance));
#ifdef _WIN32
 if(window){VkWin32SurfaceCreateInfoKHR si{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};si.hinstance=GetModuleHandleW(nullptr);si.hwnd=static_cast<HWND>(window);check(vkCreateWin32SurfaceKHR(instance,&si,nullptr,&surface));}
#endif
 uint32_t n=0;check(vkEnumeratePhysicalDevices(instance,&n,nullptr));std::vector<VkPhysicalDevice> devices(n);check(vkEnumeratePhysicalDevices(instance,&n,devices.data()));
 int best=-1;for(auto d:devices){VkPhysicalDeviceProperties p{};vkGetPhysicalDeviceProperties(d,&p);if(p.apiVersion<VK_API_VERSION_1_1)continue;uint32_t q=0;vkGetPhysicalDeviceQueueFamilyProperties(d,&q,nullptr);std::vector<VkQueueFamilyProperties> qs(q);vkGetPhysicalDeviceQueueFamilyProperties(d,&q,qs.data());for(uint32_t i=0;i<q;++i)if(qs[i].queueCount&&(qs[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)){if(p.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU)continue;if(surface){VkBool32 supported=VK_FALSE;if(vkGetPhysicalDeviceSurfaceSupportKHR(d,i,surface,&supported)!=VK_SUCCESS||!supported)continue;uint32_t count=0;vkEnumerateDeviceExtensionProperties(d,nullptr,&count,nullptr);std::vector<VkExtensionProperties> ext(count);vkEnumerateDeviceExtensionProperties(d,nullptr,&count,ext.data());bool found=false;for(auto& e:ext)if(std::string(e.extensionName)==VK_KHR_SWAPCHAIN_EXTENSION_NAME)found=true;if(!found)continue;}int score=p.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?2:1;if(score>best){best=score;gpu=d;family=i;}break;}}
 if(!gpu)throw std::runtime_error("No graphics device");
 float priority=1;VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};qi.queueFamilyIndex=family;qi.queueCount=1;qi.pQueuePriorities=&priority;VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};di.queueCreateInfoCount=1;di.pQueueCreateInfos=&qi;const char* swap=VK_KHR_SWAPCHAIN_EXTENSION_NAME;if(surface){di.enabledExtensionCount=1;di.ppEnabledExtensionNames=&swap;}check(vkCreateDevice(gpu,&di,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
 VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};pc.queueFamilyIndex=family;pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;check(vkCreateCommandPool(device,&pc,nullptr,&pool));
 }
 uint32_t type(uint32_t bits,VkMemoryPropertyFlags flags){VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(gpu,&p);for(uint32_t i=0;i<p.memoryTypeCount;++i)if((bits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags)return i;throw std::runtime_error("Memory type");}
};
struct Atlas {
 Context& c;uint32_t side;VkImage image{};VkDeviceMemory memory{};VkImageView view{};
 explicit Atlas(Context& ctx,uint32_t size):c(ctx),side(size){}
 ~Atlas(){if(view)vkDestroyImageView(c.device,view,nullptr);if(image)vkDestroyImage(c.device,image,nullptr);if(memory)vkFreeMemory(c.device,memory,nullptr);}
 void init(){VkImageCreateInfo i{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};i.imageType=VK_IMAGE_TYPE_2D;i.format=VK_FORMAT_R8G8B8A8_UNORM;i.extent={side,side,1};i.mipLevels=1;i.arrayLayers=1;i.samples=VK_SAMPLE_COUNT_1_BIT;i.tiling=VK_IMAGE_TILING_OPTIMAL;i.usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;Context::check(vkCreateImage(c.device,&i,nullptr,&image));VkMemoryRequirements r{};vkGetImageMemoryRequirements(c.device,image,&r);VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=r.size;a.memoryTypeIndex=c.type(r.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);Context::check(vkAllocateMemory(c.device,&a,nullptr,&memory));Context::check(vkBindImageMemory(c.device,image,memory,0));VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};v.image=image;v.viewType=VK_IMAGE_VIEW_TYPE_2D;v.format=i.format;v.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};Context::check(vkCreateImageView(c.device,&v,nullptr,&view));}
 void upload(VkCommandBuffer cmd,VkBuffer buffer){VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};b.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;b.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;b.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&b);VkBufferImageCopy r{};r.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};r.imageExtent={side,side,1};vkCmdCopyBufferToImage(cmd,buffer,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&r);b.oldLayout=b.newLayout;b.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&b);}
};

#include <memory>
#include <cstring>
#include <limits>
#ifdef _WIN32
#define WCW_API extern "C" __declspec(dllexport)
#else
#define WCW_API extern "C" __attribute__((visibility("default")))
#endif
namespace {
thread_local std::string last_error;
struct Session {
 Context c;
 std::unique_ptr<Atlas> atlas;
 std::unique_ptr<wcw::MeshBuffers> mesh;
 wcw::AnimatedPose animatedPose;
 // Slot zero uses mesh->vertices. Additional slots have their own
 // host-visible vertex buffer; indices/atlas/pipeline remain shared.
 std::array<std::unique_ptr<wcw::MeshBuffer>,2> extraPoseBuffers;
 std::unique_ptr<SwapchainTarget> swapchain;
 std::vector<std::unique_ptr<wcw::OffscreenTarget>> presentTargets;
 std::unique_ptr<wcw::OffscreenTarget> target;
 std::unique_ptr<wcw::MeshPipeline> pipeline;
 std::unique_ptr<wcw::MeshTextureBinding> binding;
 std::unique_ptr<wcw::MeshBuffers> lines;
 std::unique_ptr<Atlas> lineAtlas;
 std::unique_ptr<wcw::MeshPipeline> linePipeline;
 std::unique_ptr<wcw::MeshTextureBinding> lineBinding;
 std::unique_ptr<wcw::FrameReadback> read;
 VkCommandBuffer cmd{};
 VkCommandBuffer extraCmd[2]{};

 uint32_t frameCount=2;
 uint32_t frameSlot=0;
 std::string gpu;
 uint32_t w,h;
 bool shaderFiltering=false;
 wcw::TextureFilter filter=wcw::TextureFilter::Nearest;
 Session(const char* meshPath,const char* atlasPath,const char* shaders,uint32_t width,uint32_t height,int linear,void* window=nullptr,bool vsync=true,uint32_t frames=2,bool animated=false):w(width),h(height){
  if(frames<1||frames>3)throw std::runtime_error("Invalid frames in flight");frameCount=frames;
  if(!w||!h||w>4096||h>4096)throw std::runtime_error("Invalid dimensions");
  bool lineList=false;
  auto m=wcw::loadCandidateMesh(meshPath,&lineList);
  if(lineList&&!window)throw std::runtime_error("Line geometry requires direct presentation");
  if(animated&&lineList)throw std::runtime_error("Animated preview requires a triangle mesh");
  // CAT pose input is in the original packet-corner order, including
  // coincident vertices and UV seams. Static-only optimization is safe.
  if(window&&!animated){m.deduplicate();wcw::optimizeVertexFetch(m);}
  std::ifstream f(atlasPath,std::ios::binary|std::ios::ate);
  auto bytes=f.tellg();uint32_t side=0;
  for(uint32_t n=256;n<=8192;n*=2)if(bytes==std::streamoff(uint64_t(n)*n*4))side=n;
  if(!side)throw std::runtime_error("Invalid atlas");
  f.seekg(0);std::vector<uint8_t> rgba(size_t(side)*side*4);
  if(!f.read(reinterpret_cast<char*>(rgba.data()),rgba.size()))throw std::runtime_error("Truncated atlas");
  f.close();c.init(window);VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(c.gpu,&props);gpu=props.deviceName;
  if(side>props.limits.maxImageDimension2D)throw std::runtime_error("Atlas exceeds device limits");
  atlas=std::make_unique<Atlas>(c,side);atlas->init();
  if(animated){
   animatedPose=wcw::AnimatedPose(m.vertices,window?frameCount:1);
   mesh=std::make_unique<wcw::MeshBuffers>(c.gpu,c.device,m,3);
   if(window)for(uint32_t slot=1;slot<frameCount;++slot)
    extraPoseBuffers[slot-1]=std::make_unique<wcw::MeshBuffer>(c.gpu,c.device,m.vertices.data(),VkDeviceSize(m.vertices.size())*sizeof(wcw::MeshVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  }else mesh=std::make_unique<wcw::MeshBuffers>(c.gpu,c.device,m,lineList?2:3,c.queue,c.pool);
  if(window){
   swapchain=std::make_unique<SwapchainTarget>(c.gpu,c.device,c.surface,w,h,vsync,true);
   auto extent=swapchain->size();
   for(auto image:swapchain->colorImages())presentTargets.push_back(std::make_unique<wcw::OffscreenTarget>(c.gpu,c.device,extent.width,extent.height,image,swapchain->colorFormat()));
   if(presentTargets.empty())throw std::runtime_error("No swapchain images");
  }else target=std::make_unique<wcw::OffscreenTarget>(c.gpu,c.device,w,h);
  // A separate shader filename prevents old SPIR-V from interpreting the
  // new filter bits as object picking. Existing callers retain 0/1 support.
  shaderFiltering=std::filesystem::is_regular_file(std::filesystem::path(shaders)/"mesh_filter.frag.spv");
  filter=linear?wcw::TextureFilter::Bilinear:wcw::TextureFilter::Nearest;
  pipeline=std::make_unique<wcw::MeshPipeline>(c.device,renderPass(),shaders,lineList?VK_PRIMITIVE_TOPOLOGY_LINE_LIST:VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,shaderFiltering);
  binding=std::make_unique<wcw::MeshTextureBinding>(c.device,pipeline->descriptors,atlas->view,!shaderFiltering&&linear?VK_FILTER_LINEAR:VK_FILTER_NEAREST);
  if(!window)read=std::make_unique<wcw::FrameReadback>(c.gpu,c.device,*target);
  VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};a.commandPool=c.pool;a.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;a.commandBufferCount=1;Context::check(vkAllocateCommandBuffers(c.device,&a,&cmd));
  if(window)for(uint32_t i=0;i+1<frameCount;++i){Context::check(vkAllocateCommandBuffers(c.device,&a,&extraCmd[i]));}
  wcw::MeshBuffer staging(c.gpu,c.device,rgba.data(),rgba.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
  begin();atlas->upload(cmd,staging.get());submit();
 }
 VkRenderPass renderPass()const{return swapchain?presentTargets.front()->pass:target->pass;}
 ~Session(){if(c.device)vkDeviceWaitIdle(c.device);}
 void begin(){Context::check(vkResetCommandBuffer(cmd,0));VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};Context::check(vkBeginCommandBuffer(cmd,&b));}
 void submit(){Context::check(vkEndCommandBuffer(cmd));VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO};sub.commandBufferCount=1;sub.pCommandBuffers=&cmd;Context::check(vkQueueSubmit(c.queue,1,&sub,VK_NULL_HANDLE));Context::check(vkQueueWaitIdle(c.queue));}
 void attachLines(const char* path,const char* atlasPath,const char* shaders){
  if(!swapchain)throw std::runtime_error("Line overlay requires direct presentation");
  bool isLine=false;auto m=wcw::loadCandidateMesh(path,&isLine);
  if(!isLine)throw std::runtime_error("Expected WCL2 overlay");
  m.deduplicate();wcw::optimizeVertexFetch(m);
  std::ifstream f(atlasPath,std::ios::binary|std::ios::ate);
  auto bytes=f.tellg();uint32_t side=0;
  for(uint32_t n=256;n<=8192;n*=2)if(bytes==std::streamoff(uint64_t(n)*n*4))side=n;
  VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(c.gpu,&props);
  if(!side||side>props.limits.maxImageDimension2D)throw std::runtime_error("Invalid line atlas");
  f.seekg(0);std::vector<uint8_t> rgba(size_t(side)*side*4);
  if(!f.read(reinterpret_cast<char*>(rgba.data()),rgba.size()))throw std::runtime_error("Truncated line atlas");
  auto a=std::make_unique<Atlas>(c,side);a->init();
  auto mBuffer=std::make_unique<wcw::MeshBuffers>(c.gpu,c.device,m,2,c.queue,c.pool);
  auto p=std::make_unique<wcw::MeshPipeline>(c.device,renderPass(),shaders,VK_PRIMITIVE_TOPOLOGY_LINE_LIST);
  auto b=std::make_unique<wcw::MeshTextureBinding>(c.device,p->descriptors,a->view,VK_FILTER_NEAREST);
  wcw::MeshBuffer staging(c.gpu,c.device,rgba.data(),rgba.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
  Context::check(vkDeviceWaitIdle(c.device));begin();a->upload(cmd,staging.get());submit();
  lineBinding.reset();linePipeline.reset();lineAtlas.reset();lines.reset();
  lineAtlas=std::move(a);lines=std::move(mBuffer);linePipeline=std::move(p);lineBinding=std::move(b);
 }
 void setTextureFilter(unsigned mode){
  auto requested=wcw::texture_filter_from(mode);
  if(!shaderFiltering){if(requested==filter)return;throw std::runtime_error("Install the updated Vulkan filtering shader with the renderer DLL");}
  // The mode is recorded with each draw. No sampler mutation, re-upload,
  // animation reset, command-buffer race or device recreation is needed.
  filter=requested;
 }
 wcw::TextureFilter drawFilter()const{return shaderFiltering?filter:wcw::TextureFilter::Nearest;}
 void uploadPose(uint32_t slot,wcw::MeshBuffer& vertices){
  if(!animatedPose.active()||!animatedPose.needsUpload(slot))return;
  const auto& latest=animatedPose.vertices();
  vertices.writeHost(latest.data(),latest.size()*sizeof(wcw::MeshVertex));
  animatedPose.uploaded(slot);
 }
 void updatePositions(const float* xyz,size_t count){
  animatedPose.update(xyz,count);
  // Direct mode only stages CPU data here. Present waits for the specific
  // slot before writing it, so another frame can still execute on the GPU.
  if(!swapchain){
   Context::check(vkQueueWaitIdle(c.queue));
   uploadPose(0,mesh->vertices);
  }
 }
 void present(const float* matrix){
  if(!swapchain||!matrix)throw std::runtime_error("Invalid presentation session");
  for(int i=0;i<16;++i)if(!std::isfinite(matrix[i]))throw std::runtime_error("Invalid matrix");
  auto slot=frameSlot;
  auto index=swapchain->acquire(slot);
  // acquire waits for this slot's submit fence. The corresponding vertex
  // buffer is now safe to modify, independently of other in-flight slots.
  auto* vertices=animatedPose.active()&&slot?extraPoseBuffers[slot-1].get():&mesh->vertices;
  if(animatedPose.active())uploadPose(slot,*vertices);
  auto command=slot?extraCmd[slot-1]:cmd;
  auto& output=*presentTargets.at(index);
  Context::check(vkResetCommandBuffer(command,0));
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  Context::check(vkBeginCommandBuffer(command,&bi));
  output.begin(command,false,true);
  pipeline->draw(command,*mesh,binding->set,matrix,output.width,output.height,false,drawFilter(),vertices);
  if(lines)linePipeline->draw(command,*lines,lineBinding->set,matrix,output.width,output.height,false);
  output.end(command);
  Context::check(vkEndCommandBuffer(command));
  swapchain->present(c.queue,command,index,slot);
  frameSlot=(slot+1)%frameCount;
 }
 void render(const float* matrix,bool pick,uint8_t* out,size_t size){
  if(!read)throw std::runtime_error("Readback unavailable in presentation session");
  if(!matrix||!out||size!=size_t(w)*h*4)throw std::runtime_error("Invalid frame buffer");
  for(int i=0;i<16;++i)if(!std::isfinite(matrix[i]))throw std::runtime_error("Invalid matrix");
  begin();target->begin(cmd,true);pipeline->draw(cmd,*mesh,binding->set,matrix,w,h,pick,drawFilter());target->end(cmd);read->record(cmd,*target);submit();
  auto pixels=read->pixels();std::memcpy(out,pixels.data(),size);
 }
};
}
WCW_API unsigned wcw_vk_abi(){return 1;}
WCW_API const char* wcw_vk_error(){return last_error.c_str();}
WCW_API int wcw_vk_set_texture_filter(void* handle,unsigned mode){
 try{last_error.clear();if(!handle)throw std::runtime_error("Invalid session");static_cast<Session*>(handle)->setTextureFilter(mode);return 1;}catch(const std::exception& e){last_error=e.what();return 0;}catch(...){last_error="Unknown Vulkan error";return 0;}
}
WCW_API void* wcw_vk_create(const char* mesh,const char* atlas,const char* shaders,uint32_t w,uint32_t h,int linear){
 try{last_error.clear();if(!mesh||!atlas||!shaders)throw std::runtime_error("Missing asset path");return new Session(mesh,atlas,shaders,w,h,linear);}catch(const std::exception& e){last_error=e.what();return nullptr;}catch(...){last_error="Unknown Vulkan error";return nullptr;}
}
WCW_API const char* wcw_vk_device(void* handle){return handle?static_cast<Session*>(handle)->gpu.c_str():"";}
WCW_API int wcw_vk_render(void* handle,const float* matrix,int picking,uint8_t* out,size_t size){
 try{last_error.clear();if(!handle)throw std::runtime_error("Invalid session");static_cast<Session*>(handle)->render(matrix,picking!=0,out,size);return 1;}catch(const std::exception& e){last_error=e.what();return 0;}catch(...){last_error="Unknown Vulkan error";return 0;}
}
WCW_API void wcw_vk_destroy(void* handle){delete static_cast<Session*>(handle);}

WCW_API void* wcw_vk_create_direct(const char* mesh,const char* atlas,const char* shaders,uint32_t w,uint32_t h,int linear,void* window){
 try{last_error.clear();if(!mesh||!atlas||!shaders||!window)throw std::runtime_error("Missing asset path or window");return new Session(mesh,atlas,shaders,w,h,linear,window);}catch(const std::exception& e){last_error=e.what();return nullptr;}catch(...){last_error="Unknown Vulkan error";return nullptr;}
}
WCW_API int wcw_vk_present(void* handle,const float* matrix){
 try{last_error.clear();if(!handle)throw std::runtime_error("Invalid session");static_cast<Session*>(handle)->present(matrix);return 1;}catch(const std::exception& e){last_error=e.what();return 0;}catch(...){last_error="Unknown Vulkan error";return 0;}
}

WCW_API void* wcw_vk_create_direct_mode(const char* mesh,const char* atlas,const char* shaders,uint32_t w,uint32_t h,int linear,void* window,int vsync){
 try{last_error.clear();if(!mesh||!atlas||!shaders||!window)throw std::runtime_error("Missing asset path or window");return new Session(mesh,atlas,shaders,w,h,linear,window,vsync!=0);}catch(const std::exception& e){last_error=e.what();return nullptr;}catch(...){last_error="Unknown Vulkan error";return nullptr;}
}

WCW_API int wcw_vk_attach_lines(void* handle,const char* mesh,const char* atlas,const char* shaders){
 try{last_error.clear();if(!handle||!mesh||!atlas||!shaders)throw std::runtime_error("Missing line overlay arguments");static_cast<Session*>(handle)->attachLines(mesh,atlas,shaders);return 1;}catch(const std::exception& e){last_error=e.what();return 0;}catch(...){last_error="Unknown Vulkan error";return 0;}
}

WCW_API void* wcw_vk_create_direct_buffered(const char* mesh,const char* atlas,const char* shaders,uint32_t w,uint32_t h,int linear,void* window,int vsync,uint32_t frames){
 try{last_error.clear();if(!mesh||!atlas||!shaders||!window)throw std::runtime_error("Missing asset path or window");return new Session(mesh,atlas,shaders,w,h,linear,window,vsync!=0,frames);}catch(const std::exception& e){last_error=e.what();return nullptr;}catch(...){last_error="Unknown Vulkan error";return nullptr;}
}


// Additive ABI: old static and off-screen entry points remain unchanged.
WCW_API void* wcw_vk_create_direct_animated_buffered(const char* mesh,const char* atlas,const char* shaders,uint32_t w,uint32_t h,int linear,void* window,int vsync,uint32_t frames){
 try{last_error.clear();if(!mesh||!atlas||!shaders||!window)throw std::runtime_error("Missing asset path or window");return new Session(mesh,atlas,shaders,w,h,linear,window,vsync!=0,frames,true);}catch(const std::exception& e){last_error=e.what();return nullptr;}catch(...){last_error="Unknown Vulkan error";return nullptr;}
}

WCW_API void* wcw_vk_create_animated(const char* mesh,const char* atlas,const char* shaders,uint32_t w,uint32_t h,int linear){
 try{last_error.clear();if(!mesh||!atlas||!shaders)throw std::runtime_error("Missing asset path");return new Session(mesh,atlas,shaders,w,h,linear,nullptr,true,2,true);}catch(const std::exception& e){last_error=e.what();return nullptr;}catch(...){last_error="Unknown Vulkan error";return nullptr;}
}
WCW_API int wcw_vk_update_positions(void* handle,const float* xyz,size_t count){
 try{last_error.clear();if(!handle)throw std::runtime_error("Invalid session");static_cast<Session*>(handle)->updatePositions(xyz,count);return 1;}catch(const std::exception& e){last_error=e.what();return 0;}catch(...){last_error="Unknown Vulkan error";return 0;}
}

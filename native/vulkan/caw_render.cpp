#include "candidate_mesh.hpp"
#include "animation/wcw_dynamic_pose.hpp"
#include "animation/wcw_animation_session.hpp"
#include "animation/wcw_playback_clock.hpp"
#include "animation/wcw_original_trig.hpp"
#include <memory>
#include <iomanip>
#include <type_traits>
#include "mesh_pipeline.hpp"
#include "mesh_texture_binding.hpp"
#include "frame_readback.hpp"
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
 VkInstance instance{};VkDevice device{};VkPhysicalDevice gpu{};VkQueue queue{};VkCommandPool pool{};uint32_t family{};
 static void check(VkResult r){if(r!=VK_SUCCESS)throw std::runtime_error("Vulkan error "+std::to_string(int(r)));}
 ~Context(){if(device){vkDeviceWaitIdle(device);if(pool)vkDestroyCommandPool(device,pool,nullptr);vkDestroyDevice(device,nullptr);}if(instance)vkDestroyInstance(instance,nullptr);}
 void init(){
 VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.apiVersion=VK_API_VERSION_1_1;
 VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ci.pApplicationInfo=&app;check(vkCreateInstance(&ci,nullptr,&instance));
 uint32_t n=0;check(vkEnumeratePhysicalDevices(instance,&n,nullptr));std::vector<VkPhysicalDevice> devices(n);check(vkEnumeratePhysicalDevices(instance,&n,devices.data()));
 int best=-1;for(auto d:devices){VkPhysicalDeviceProperties p{};vkGetPhysicalDeviceProperties(d,&p);if(p.apiVersion<VK_API_VERSION_1_1)continue;uint32_t q=0;vkGetPhysicalDeviceQueueFamilyProperties(d,&q,nullptr);std::vector<VkQueueFamilyProperties> qs(q);vkGetPhysicalDeviceQueueFamilyProperties(d,&q,qs.data());for(uint32_t i=0;i<q;++i)if(qs[i].queueCount&&(qs[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)){if(p.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU)continue;int score=p.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?2:1;if(score>best){best=score;gpu=d;family=i;}break;}}
 if(!gpu)throw std::runtime_error("No graphics device");
 float priority=1;VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};qi.queueFamilyIndex=family;qi.queueCount=1;qi.pQueuePriorities=&priority;VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};di.queueCreateInfoCount=1;di.pQueueCreateInfos=&qi;check(vkCreateDevice(gpu,&di,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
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
int main(int argc,char** argv){
 try{
 if(argc!=4 && argc!=5 && argc!=7 && argc!=8){std::puts("Usage: WCWCAWRender mesh.wcm atlas.rgba output.ppm [front|rear|left|right|--session|--stream [width height]]");return 2;}
 std::vector<uint8_t> embeddedGroups;
 auto m=wcw::loadCandidateMesh(argv[1],nullptr,&embeddedGroups);
 std::ifstream f(argv[2],std::ios::binary|std::ios::ate);
 auto bytes=f.tellg();uint32_t side=0;
 for(uint32_t n=256;n<=8192;n*=2)if(bytes==std::streamoff(uint64_t(n)*n*4))side=n;
 if(!side)throw std::runtime_error("Invalid square RGBA atlas size");
 f.seekg(0);std::vector<uint8_t> rgba(size_t(side)*side*4);
 if(!f.read(reinterpret_cast<char*>(rgba.data()),rgba.size()))throw std::runtime_error("Truncated RGBA atlas");
 uint32_t width=512,height=512;
 VkFilter filter=VK_FILTER_NEAREST;
 if(argc>=7){
 if(std::string(argv[4])!="--stream")throw std::runtime_error("Dimensions require stream mode");
 auto dimension=[](const char* value){size_t used=0;std::string str(value);auto n=std::stoul(str,&used);if(used!=str.size()||n<1||n>4096)throw std::runtime_error("Invalid framebuffer dimension");return uint32_t(n);};
 width=dimension(argv[5]);height=dimension(argv[6]);
 if(argc==8){std::string mode=argv[7];if(mode=="linear")filter=VK_FILTER_LINEAR;else if(mode!="nearest")throw std::runtime_error("Invalid texture filter");}
 }
 Context c;c.init();VkPhysicalDeviceProperties limits{};vkGetPhysicalDeviceProperties(c.gpu,&limits);
 if(width>limits.limits.maxFramebufferWidth||height>limits.limits.maxFramebufferHeight||std::max(width,height)>limits.limits.maxImageDimension2D)throw std::runtime_error("Framebuffer exceeds device limits");
 if(side>limits.limits.maxImageDimension2D)throw std::runtime_error("Atlas exceeds GPU limits");
 Atlas atlas(c,side);atlas.init();
 wcw::MeshBuffer staging(c.gpu,c.device,rgba.data(),rgba.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
 wcw::MeshBuffers mesh(c.gpu,c.device,m,3,VK_NULL_HANDLE,VK_NULL_HANDLE,true);wcw::OffscreenTarget target(c.gpu,c.device,width,height);
 wcw::MeshPipeline pipeline(c.device,target.pass,(std::filesystem::absolute(argv[0]).parent_path()/"shaders").string());
 wcw::MeshTextureBinding binding(c.device,pipeline.descriptors,atlas.view,filter);wcw::FrameReadback read(c.gpu,c.device,target);
 float lo[3],hi[3];for(int i=0;i<3;++i)lo[i]=hi[i]=m.vertices[0].position[i];for(auto& v:m.vertices)for(int i=0;i<3;++i){lo[i]=std::min(lo[i],v.position[i]);hi[i]=std::max(hi[i],v.position[i]);}
 // X is vertical; Y is candidate depth; Z is horizontal.
 bool stream=argc>=5 && std::string(argv[4])=="--stream";
 bool session=(argc==5 && std::string(argv[4])=="--session")||stream;
 std::string view=argc==5&&!session?argv[4]:"front";
 float extent=std::max({hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2]});if(!(extent>0))throw std::runtime_error("Empty bounds");float s=1.8f/extent;
 int horizontal=2,depth=1;float sign=1;
 if(view=="rear")sign=-1;
 else if(view=="left"){horizontal=1;depth=2;sign=-1;}
 else if(view=="right"){horizontal=1;depth=2;}
 else if(view!="front")throw std::runtime_error("Unknown camera view");
 float matrix[16]={};matrix[horizontal*4]=s*sign;matrix[1]=-s;matrix[depth*4+2]=s*.5f*sign*(depth==1?1:-1);
 matrix[12]=-matrix[horizontal*4]*(hi[horizontal]+lo[horizontal])*.5f;
 matrix[13]=s*(hi[0]+lo[0])*.5f;
 matrix[14]=.5f-matrix[depth*4+2]*(hi[depth]+lo[depth])*.5f;matrix[15]=1;
 VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};a.commandPool=c.pool;a.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;a.commandBufferCount=1;VkCommandBuffer cmd{};Context::check(vkAllocateCommandBuffers(c.device,&a,&cmd));bool uploaded=false;
 using Clock=std::chrono::steady_clock;
 auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
 double record_ms=0,queue_ms=0,previous_pipe_ms=0;
 auto frame=[&](const float* transform,bool picking=false){
 auto start=Clock::now();
 Context::check(vkResetCommandBuffer(cmd,0));
 VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
 Context::check(vkBeginCommandBuffer(cmd,&b));
 if(!uploaded)atlas.upload(cmd,staging.get());
 target.begin(cmd,stream);pipeline.draw(cmd,mesh,binding.set,transform,width,height,picking);target.end(cmd);read.record(cmd,target);
 Context::check(vkEndCommandBuffer(cmd));VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO};sub.commandBufferCount=1;sub.pCommandBuffers=&cmd;
 auto recorded=Clock::now();
 Context::check(vkQueueSubmit(c.queue,1,&sub,VK_NULL_HANDLE));Context::check(vkQueueWaitIdle(c.queue));uploaded=true;
 auto finished=Clock::now();record_ms=ms(start,recorded);queue_ms=ms(recorded,finished);
 if(!stream)read.savePPM(argv[3]);
 };
 if(!session){frame(matrix);std::printf("Rendered %zu triangles to %s\n",m.indices.size()/3,argv[3]);return 0;}
 VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(c.gpu,&props);
 // Stream protocol: a newline-terminated READY header, followed by
 // one FRAME width height byte_count header and raw RGBA bytes per request.
 // The command input consists of 16 whitespace-separated finite floats.
#ifdef _WIN32
 if(stream)_setmode(_fileno(stdout),_O_BINARY);
#endif
 std::cout<<"READY "<<props.deviceName<<std::endl;
 // Diagnostic native animation input: explicit bind transforms, base matrices,
 // root, trig table and offsets in text form, in original group order.
 std::unique_ptr<wcw::AnimationSession> animation;
 std::unique_ptr<wcw::PlaybackClock> playback;
 std::string line;
 while(std::getline(std::cin,line)){
 if(line=="QUIT")break;
 if(line.rfind("ANIMLOAD ",0)==0||line.rfind("ANIMLOADAUTO ",0)==0){
  try{
   const bool automatic=line.rfind("ANIMLOADAUTO ",0)==0;
   std::istringstream args(line.substr(automatic?13:9));
   std::string catPath,groupPath,rigPath,extra;
   if(!(args>>std::quoted(catPath)>>std::quoted(groupPath)>>std::quoted(rigPath)))
    throw std::runtime_error("Expected CAT, WCG1 and rig paths");
   std::optional<int32_t> normalization;
   std::optional<std::string> exePath;
   bool staticBind=false;
   while(args>>extra){
    if(extra=="UNSCALED"&&!normalization){
     int32_t q;
     if(!(args>>q))throw std::runtime_error("Invalid Q16 normalization");
     normalization=q;
    }else if(extra=="STATICBIND"&&automatic&&!staticBind){
     staticBind=true;
    }else if(extra=="EXE"&&automatic&&!exePath){
     std::string path;
     if(!(args>>std::quoted(path))||path.empty())throw std::runtime_error("Expected executable path");
     exePath=path;
    }else throw std::runtime_error("Invalid or duplicate animation option");
   }
   std::ifstream catFile(catPath,std::ios::binary|std::ios::ate);
   auto size=catFile.tellg();
   if(size<=0||size>65535)throw std::runtime_error("CAT size");
   catFile.seekg(0);std::vector<uint8_t> bytes(static_cast<size_t>(size));
   if(!catFile.read(reinterpret_cast<char*>(bytes.data()),size))throw std::runtime_error("CAT read");
   std::ifstream rig(rigPath);
   auto read=[&](auto& v){
    long long n;
    using T=std::decay_t<decltype(v)>;
    if(!(rig>>n)||n<std::numeric_limits<T>::min()||n>std::numeric_limits<T>::max())
     throw std::runtime_error("Invalid rig value");
    v=static_cast<T>(n);
   };
   auto rotation=[&](wcw::Rotation& r){for(auto& row:r)for(auto& v:row)read(v);};
   auto transform=[&](wcw::JointTransform& j){rotation(j.rotation);for(auto& v:j.translation)read(v);};
   wcw::SkeletonTransforms bind{};wcw::PoseRotations base{};wcw::JointTransform root{};
   wcw::TrigTable trig{};wcw::JointPositions offsets{};
   if(!staticBind)for(auto& j:bind)transform(j);
   if(!automatic)for(auto& r:base)rotation(r);
   transform(root);
   if(exePath)trig=wcw::loadOriginalTrig(*exePath);
   else for(auto& pair:trig)for(auto& v:pair)read(v);
   if(automatic){base=wcw::originalBaseRotations(trig);offsets=wcw::originalOffsets;}
   else for(auto& p:offsets)for(auto& v:p)read(v);
   if(rig>>extra)throw std::runtime_error("Trailing rig data");
   if(staticBind){
    auto bindRoot=root;
    if(normalization)bindRoot.rotation=wcw::scaledBaseRotation(root.rotation,*normalization);
    bind=wcw::staticBindTransforms(base,bindRoot,offsets);
   }
   if(groupPath=="EMBEDDED"&&embeddedGroups.size()!=m.vertices.size())
    throw std::runtime_error("Mesh has no complete embedded skeletal binding");
   auto groups=groupPath=="EMBEDDED"?embeddedGroups:wcw::loadCornerGroups(groupPath,m.vertices.size());
   auto next=std::make_unique<wcw::AnimationSession>(m,groups,bind,wcw::CatNative(std::move(bytes)),base,root,trig,offsets,normalization);
   auto clock=std::make_unique<wcw::PlaybackClock>(next->durationTicks()/2184u);
   animation=std::move(next);
   playback=std::move(clock);
   std::cout<<"ANIM OK "<<animation->durationTicks()<<std::endl;
  }catch(const std::exception& e){std::cout<<"ERROR "<<e.what()<<std::endl;}
  continue;
 }
 if(line.rfind("ANIMFRAME ",0)==0){
  try{
   std::istringstream args(line.substr(10));uint32_t tick;std::string extra;
   if(!animation||!(args>>tick)||args>>extra)throw std::runtime_error("Invalid animation frame request");
   animation->uploadFrame(mesh,tick);
   playback->seek(tick);
   std::cout<<"ANIMFRAME OK"<<std::endl;
  }catch(const std::exception& e){std::cout<<"ERROR "<<e.what()<<std::endl;}
  continue;
 }
 if(line.rfind("ANIMPLAY ",0)==0){
  try{
   if(!animation||!playback)throw std::runtime_error("No animation loaded");
   std::istringstream args(line.substr(9));std::string op,extra;
   if(!(args>>op))throw std::runtime_error("Missing playback operation");
   auto next=*playback;
   if(op=="PLAY")next.play(true);
   else if(op=="PAUSE")next.play(false);
   else if(op=="LOOP"){int v;if(!(args>>v)||(v!=0&&v!=1))throw std::runtime_error("Invalid loop");next.loop(v!=0);}
   else if(op=="SPEED"){double v;if(!(args>>v))throw std::runtime_error("Invalid speed");next.speed(v);}
   else if(op=="STEP"){int v;if(!(args>>v))throw std::runtime_error("Invalid step");next.step(v);}
   else if(op=="SEEK"){uint32_t v;if(!(args>>v)||v>=animation->durationTicks())throw std::runtime_error("Invalid seek");next.seek(v);}
   else if(op=="ADVANCE"){double v;if(!(args>>v))throw std::runtime_error("Invalid elapsed time");next.advance(v);}
   else throw std::runtime_error("Unknown playback operation");
   if(args>>extra)throw std::runtime_error("Trailing playback arguments");
   animation->uploadFrame(mesh,next.tick());
   *playback=next;
   std::cout<<"ANIMPLAY OK "<<playback->tick()<<" "<<playback->playing()<<std::endl;
  }catch(const std::exception& e){std::cout<<"ERROR "<<e.what()<<std::endl;}
  continue;
 }
 // Diagnostic frame updates: positions only, original corner order.
 // Previous frame waits for the graphics queue before returning.
 if(line.rfind("POSE ",0)==0){
  std::istringstream poseInput(line.substr(5));
  auto vertices=m.vertices;
  bool ok=true;
  for(auto& v:vertices)for(float& x:v.position)
   if(!(poseInput>>x)||!std::isfinite(x)){ok=false;break;}
  std::string tail;if(poseInput>>tail)ok=false;
  if(!ok){std::cout<<"ERROR invalid pose"<<std::endl;continue;}
  mesh.updateVertices(vertices);
  std::cout<<"POSE OK"<<std::endl;continue;
 }
 std::istringstream input(line);float transform[16];bool valid=true;
 for(float& v:transform){if(!(input>>v)||!std::isfinite(v)){valid=false;break;}}
 std::string extra;bool picking=false;if(input>>extra){if(extra=="PICK"&&stream)picking=true;else valid=false;if(input>>extra)valid=false;}
 if(!valid){std::cout<<"ERROR invalid matrix"<<std::endl;continue;}
 frame(transform,picking);
 if(stream){auto start=Clock::now();auto pixels=read.pixels();auto mapped=Clock::now();std::cout<<"FRAME "<<width<<" "<<height<<" "<<pixels.size()<<" "<<record_ms<<" "<<queue_ms<<" "<<ms(start,mapped)<<" "<<previous_pipe_ms<<"\n";std::cout.write(reinterpret_cast<const char*>(pixels.data()),static_cast<std::streamsize>(pixels.size()));std::cout.flush();previous_pipe_ms=ms(mapped,Clock::now());}
 else std::cout<<"FRAME"<<std::endl;
 }
 return 0;
 }catch(const std::exception& e){std::printf("FAIL: %s\n",e.what());return 1;}
}

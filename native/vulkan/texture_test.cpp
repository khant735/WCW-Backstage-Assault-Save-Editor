#include <vulkan/vulkan.h>
#include <cstdio>
#include <vector>
#include <cstring>
#include <stdexcept>
#include <cstdint>
#include <string>
static void check(VkResult r){if(r!=VK_SUCCESS)throw std::runtime_error("Vulkan error "+std::to_string(int(r)));}
struct Test {
 VkInstance instance{}; VkDevice device{}; VkPhysicalDevice gpu{}; VkQueue queue{}; uint32_t family{};
 VkCommandPool pool{}; VkBuffer buffer{}; VkDeviceMemory host{},local{}; VkImage image{}; std::vector<VkImage> images; std::vector<VkDeviceMemory> memories;
 ~Test(){if(device){vkDeviceWaitIdle(device);if(pool)vkDestroyCommandPool(device,pool,nullptr);for(auto x:images)vkDestroyImage(device,x,nullptr);if(buffer)vkDestroyBuffer(device,buffer,nullptr);for(auto x:memories)vkFreeMemory(device,x,nullptr);if(host)vkFreeMemory(device,host,nullptr);vkDestroyDevice(device,nullptr);}if(instance)vkDestroyInstance(instance,nullptr);}
 uint32_t type(uint32_t bits,VkMemoryPropertyFlags flags){VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(gpu,&p);for(uint32_t i=0;i<p.memoryTypeCount;++i)if((bits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags)return i;throw std::runtime_error("No matching memory type");}
 void run(uint32_t side, uint32_t count){
 std::printf("Starting stage: %u textures, %llu MiB payload\n",count,(unsigned long long)(uint64_t(side)*side*4*count/1048576));
 VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.apiVersion=VK_API_VERSION_1_1;
 VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ci.pApplicationInfo=&app;check(vkCreateInstance(&ci,nullptr,&instance));
 uint32_t n=0;check(vkEnumeratePhysicalDevices(instance,&n,nullptr));std::vector<VkPhysicalDevice> ds(n);check(vkEnumeratePhysicalDevices(instance,&n,ds.data()));
 int best=-1;
 for(auto d:ds){VkPhysicalDeviceProperties p{};vkGetPhysicalDeviceProperties(d,&p);if(p.apiVersion<VK_API_VERSION_1_1||p.limits.maxImageDimension2D<side)continue;uint32_t qn=0;vkGetPhysicalDeviceQueueFamilyProperties(d,&qn,nullptr);std::vector<VkQueueFamilyProperties> qs(qn);vkGetPhysicalDeviceQueueFamilyProperties(d,&qn,qs.data());for(uint32_t i=0;i<qn;++i)if(qs[i].queueCount&&(qs[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)){int score=p.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?2:1;if(score>best){gpu=d;family=i;best=score;}break;}}
 if(!gpu)throw std::runtime_error("No suitable graphics device");
 VkPhysicalDeviceProperties p{};vkGetPhysicalDeviceProperties(gpu,&p);std::printf("GPU: %s\n",p.deviceName);
 float priority=1;VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};qi.queueFamilyIndex=family;qi.queueCount=1;qi.pQueuePriorities=&priority;VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};di.queueCreateInfoCount=1;di.pQueueCreateInfos=&qi;check(vkCreateDevice(gpu,&di,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
 VkDeviceSize bytes=VkDeviceSize(side)*side*4;
 VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};bc.size=bytes;bc.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;check(vkCreateBuffer(device,&bc,nullptr,&buffer));
 VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,buffer,&req);VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ma.allocationSize=req.size;ma.memoryTypeIndex=type(req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);check(vkAllocateMemory(device,&ma,nullptr,&host));check(vkBindBufferMemory(device,buffer,host,0));
 images.reserve(count);memories.reserve(count);
 VkImageCreateInfo ic{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};ic.imageType=VK_IMAGE_TYPE_2D;ic.format=VK_FORMAT_R8G8B8A8_UNORM;ic.extent={side,side,1};ic.mipLevels=1;ic.arrayLayers=1;ic.samples=VK_SAMPLE_COUNT_1_BIT;ic.tiling=VK_IMAGE_TILING_OPTIMAL;ic.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;for(uint32_t j=0;j<count;++j){std::printf("Allocating texture %u/%u\n",j+1,count);image=VK_NULL_HANDLE;local=VK_NULL_HANDLE;check(vkCreateImage(device,&ic,nullptr,&image));images.push_back(image);vkGetImageMemoryRequirements(device,image,&req);ma.allocationSize=req.size;ma.memoryTypeIndex=type(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);check(vkAllocateMemory(device,&ma,nullptr,&local));memories.push_back(local);check(vkBindImageMemory(device,image,local,0));}
 uint32_t index=0;
 auto pattern=[&](VkDeviceSize i){return uint8_t((i*37+(i>>8)*13+(i>>16)+index*53)&255);};void* ptr=nullptr;
 VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};pc.queueFamilyIndex=family;pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;check(vkCreateCommandPool(device,&pc,nullptr,&pool));VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=pool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;VkCommandBuffer cmd{};check(vkAllocateCommandBuffers(device,&ca,&cmd));
 VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;
 VkBufferImageCopy region{};region.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};region.imageExtent={side,side,1};
 for(index=0;index<count;++index){std::printf("Uploading texture %u/%u\n",index+1,count);image=images[index];check(vkMapMemory(device,host,0,bytes,0,&ptr));for(VkDeviceSize i=0;i<bytes;++i)static_cast<uint8_t*>(ptr)[i]=pattern(i);vkUnmapMemory(device,host);check(vkResetCommandBuffer(cmd,0));check(vkBeginCommandBuffer(cmd,&begin));
 VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};barrier.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;barrier.image=image;barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
 vkCmdCopyBufferToImage(cmd,buffer,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
 barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
 check(vkEndCommandBuffer(cmd));check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE));check(vkQueueWaitIdle(queue));}
 for(index=count;index>0;){--index;std::printf("Verifying texture %u/%u\n",index+1,count);image=images[index];
 check(vkMapMemory(device,host,0,bytes,0,&ptr));std::memset(ptr,0,size_t(bytes));vkUnmapMemory(device,host);
 check(vkResetCommandBuffer(cmd,0));check(vkBeginCommandBuffer(cmd,&begin));vkCmdCopyImageToBuffer(cmd,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buffer,1,&region);VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};mb.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;mb.dstAccessMask=VK_ACCESS_HOST_READ_BIT;vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&mb,0,nullptr,0,nullptr);check(vkEndCommandBuffer(cmd));check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE));check(vkQueueWaitIdle(queue));
 check(vkMapMemory(device,host,0,bytes,0,&ptr));VkDeviceSize errors=0;for(VkDeviceSize i=0;i<bytes;++i)if(static_cast<uint8_t*>(ptr)[i]!=pattern(i))++errors;vkUnmapMemory(device,host);std::printf("Texture %u: %u x %u RGBA8: %llu bytes, %llu mismatches\n",index,side,side,(unsigned long long)bytes,(unsigned long long)errors);if(errors)throw std::runtime_error("Readback mismatch");}
 std::printf("PASS: %u simultaneous textures, %llu MiB payload\n",count,(unsigned long long)(bytes*count/1048576));
 }
};
int main(){std::setvbuf(stdout,nullptr,_IONBF,0);std::puts("WCW Vulkan Stage 4 texture residency test");try{for(uint32_t count:{2u,4u,8u,16u,32u}){Test t;t.run(4096,count);}std::puts("PASS");return 0;}catch(const std::exception& e){std::printf("FAIL: %s\n",e.what());return 1;}}

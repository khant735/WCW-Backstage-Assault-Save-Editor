#pragma once
#include "offscreen_target.hpp"
#include <vector>
#include <cstring>
#include <fstream>
namespace wcw {
class FrameReadback {
 VkDevice dev;
 VkBuffer buffer=VK_NULL_HANDLE;
 VkDeviceMemory memory=VK_NULL_HANDLE;
 uint32_t w,h;
 VkDeviceSize bytes;
 void clear() noexcept {if(buffer)vkDestroyBuffer(dev,buffer,nullptr);if(memory)vkFreeMemory(dev,memory,nullptr);}
 static void check(VkResult r,const char* s){if(r!=VK_SUCCESS)throw std::runtime_error(s);}
public:
 FrameReadback(VkPhysicalDevice gpu,VkDevice device,const OffscreenTarget& target):dev(device),w(target.width),h(target.height),bytes(VkDeviceSize(w)*h*4){
 try{
 VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=bytes;b.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;b.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
 check(vkCreateBuffer(dev,&b,nullptr,&buffer),"Readback buffer");
 VkMemoryRequirements r{};vkGetBufferMemoryRequirements(dev,buffer,&r);
 VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(gpu,&p);
 uint32_t i=0;auto flags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
 for(;i<p.memoryTypeCount;++i)if((r.memoryTypeBits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags)break;
 if(i==p.memoryTypeCount)throw std::runtime_error("No coherent readback memory");
 VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=r.size;a.memoryTypeIndex=i;
 check(vkAllocateMemory(dev,&a,nullptr,&memory),"Readback allocation");check(vkBindBufferMemory(dev,buffer,memory,0),"Readback bind");
 }catch(...){clear();throw;}
 }
 ~FrameReadback(){clear();}
 FrameReadback(const FrameReadback&)=delete;
 FrameReadback& operator=(const FrameReadback&)=delete;
 void record(VkCommandBuffer cmd,const OffscreenTarget& target)const{
 if(target.width!=w||target.height!=h)throw std::invalid_argument("Readback dimensions");
 VkBufferImageCopy c{};c.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};c.imageExtent={w,h,1};
 vkCmdCopyImageToBuffer(cmd,target.image(),VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buffer,1,&c);
 VkBufferMemoryBarrier b{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=VK_ACCESS_HOST_READ_BIT;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.buffer=buffer;b.size=bytes;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,nullptr,1,&b,0,nullptr);
 }
 // Call only after the submission fence signals.
 std::vector<uint8_t> pixels()const{
 if(bytes>SIZE_MAX)throw std::runtime_error("Readback too large");
 std::vector<uint8_t> result(static_cast<size_t>(bytes));void* p=nullptr;
 check(vkMapMemory(dev,memory,0,bytes,0,&p),"Readback map");
 std::memcpy(result.data(),p,result.size());vkUnmapMemory(dev,memory);return result;
 }
 void savePPM(const char* path)const{
 auto rgba=pixels();std::ofstream f(path,std::ios::binary);f<<"P6\n"<<w<<" "<<h<<"\n255\n";
 for(size_t i=0;i<rgba.size();i+=4)f.write(reinterpret_cast<const char*>(rgba.data()+i),3);
 if(!f)throw std::runtime_error("Readback image write");
 }
};
}

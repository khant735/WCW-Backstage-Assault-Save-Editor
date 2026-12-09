#pragma once
#include "mesh_data.hpp"
#include <vulkan/vulkan.h>
#include <cstring>
namespace wcw {
class MeshBuffer {
 VkDevice device;
 VkDeviceSize capacity=0;
 bool hostWritable=false;
 VkBuffer buffer=VK_NULL_HANDLE;
 VkDeviceMemory memory=VK_NULL_HANDLE;
 void clear() noexcept {
  if(buffer)vkDestroyBuffer(device,buffer,nullptr);
  if(memory)vkFreeMemory(device,memory,nullptr);
  buffer=VK_NULL_HANDLE;memory=VK_NULL_HANDLE;
 }
public:
 MeshBuffer(VkPhysicalDevice gpu,VkDevice dev,const void* data,VkDeviceSize size,VkBufferUsageFlags usage,VkQueue queue=VK_NULL_HANDLE,VkCommandPool pool=VK_NULL_HANDLE):device(dev),capacity(size),hostWritable(!queue){
  if(!data||!size||size>SIZE_MAX)throw std::invalid_argument("empty or oversized buffer");
  try{
   VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=size;b.usage=usage|(queue?VK_BUFFER_USAGE_TRANSFER_DST_BIT:0);b.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
   if(vkCreateBuffer(device,&b,nullptr,&buffer)!=VK_SUCCESS)throw std::runtime_error("create mesh buffer");
   VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,buffer,&req);
   VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(gpu,&p);
   uint32_t type=p.memoryTypeCount;
   const VkMemoryPropertyFlags flags=queue?VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT:(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
   for(uint32_t i=0;i<p.memoryTypeCount;++i)if((req.memoryTypeBits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags){type=i;break;}
   if(type==p.memoryTypeCount)throw std::runtime_error("no compatible mesh memory");
   VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=type;
   if(vkAllocateMemory(device,&a,nullptr,&memory)!=VK_SUCCESS)throw std::runtime_error("allocate mesh memory");
   if(vkBindBufferMemory(device,buffer,memory,0)!=VK_SUCCESS)throw std::runtime_error("bind mesh memory");
   if(queue){
    MeshBuffer staging(gpu,dev,data,size,VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    VkCommandBuffer cmd{};
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=pool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;
    auto check=[](VkResult result){if(result!=VK_SUCCESS)throw std::runtime_error("Geometry upload failed");};
    check(vkAllocateCommandBuffers(dev,&ca,&cmd));
    try{
     VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};bi.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;check(vkBeginCommandBuffer(cmd,&bi));
     VkBufferCopy copy{0,0,size};vkCmdCopyBuffer(cmd,staging.get(),buffer,1,&copy);
     VkBufferMemoryBarrier barrier{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT|VK_ACCESS_INDEX_READ_BIT;barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;barrier.buffer=buffer;barrier.size=VK_WHOLE_SIZE;
     vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,0,nullptr,1,&barrier,0,nullptr);
     check(vkEndCommandBuffer(cmd));VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO};sub.commandBufferCount=1;sub.pCommandBuffers=&cmd;check(vkQueueSubmit(queue,1,&sub,VK_NULL_HANDLE));check(vkQueueWaitIdle(queue));
    }catch(...){vkQueueWaitIdle(queue);vkFreeCommandBuffers(dev,pool,1,&cmd);throw;}
    vkFreeCommandBuffers(dev,pool,1,&cmd);
    return;
   }
   void* mapped=nullptr;
   if(vkMapMemory(device,memory,0,size,0,&mapped)!=VK_SUCCESS)throw std::runtime_error("map mesh memory");
   std::memcpy(mapped,data,static_cast<size_t>(size));vkUnmapMemory(device,memory);
  }catch(...){clear();throw;}
 }
 ~MeshBuffer(){clear();}
 MeshBuffer(const MeshBuffer&)=delete;
 MeshBuffer& operator=(const MeshBuffer&)=delete;
 // Caller must ensure no pending GPU access and externally synchronize host writes.
 void updateHost(const void* data,VkDeviceSize size){
  if(!hostWritable||!data||size!=capacity)throw std::invalid_argument("mesh update requires host-visible buffer and matching size");
  void* mapped=nullptr;
  if(vkMapMemory(device,memory,0,size,0,&mapped)!=VK_SUCCESS)throw std::runtime_error("map dynamic mesh memory");
  std::memcpy(mapped,data,static_cast<size_t>(size));
  vkUnmapMemory(device,memory);
 }
 VkBuffer get()const{return buffer;}
};
class MeshBuffers {
 static VkDeviceSize indexBytes(const MeshData& m,uint32_t primitiveSize){
  if((primitiveSize!=2&&primitiveSize!=3)||m.indices.empty()||m.indices.size()%primitiveSize||m.indices.size()>UINT32_MAX)throw std::invalid_argument("index count");
  for(auto i:m.indices)if(i>=m.vertices.size())throw std::invalid_argument("index outside mesh");
  return VkDeviceSize(m.indices.size())*sizeof(uint32_t);
 }
public:
 // Owner must wait for all referencing GPU submissions before destruction.
 MeshBuffer vertices,indices;
 uint32_t indexCount;
 MeshBuffers(VkPhysicalDevice gpu,VkDevice dev,const MeshData& m,uint32_t primitiveSize=3,VkQueue queue=VK_NULL_HANDLE,VkCommandPool pool=VK_NULL_HANDLE,bool dynamicVertices=false):
 vertices(gpu,dev,m.vertices.data(),VkDeviceSize(m.vertices.size())*sizeof(MeshVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,dynamicVertices?VK_NULL_HANDLE:queue,pool),
 indices(gpu,dev,m.indices.data(),indexBytes(m,primitiveSize),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,queue,pool),
 indexCount(static_cast<uint32_t>(m.indices.size())){}
 // Preserve index buffer and topology; caller waits for the previous draw fence.
 void updateVertices(const std::vector<MeshVertex>& data){
  vertices.updateHost(data.data(),VkDeviceSize(data.size())*sizeof(MeshVertex));
 }
 void bind(VkCommandBuffer cmd)const{
  VkBuffer v=vertices.get();VkDeviceSize offset=0;
  vkCmdBindVertexBuffers(cmd,0,1,&v,&offset);
  vkCmdBindIndexBuffer(cmd,indices.get(),0,VK_INDEX_TYPE_UINT32);
 }
};
}

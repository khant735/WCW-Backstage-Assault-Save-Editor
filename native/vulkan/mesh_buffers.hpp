#pragma once
#include "mesh_data.hpp"
#include <vulkan/vulkan.h>
#include <cstring>
namespace wcw {
class MeshBuffer {
 VkDevice device;
 VkBuffer buffer=VK_NULL_HANDLE;
 VkDeviceMemory memory=VK_NULL_HANDLE;
 void clear() noexcept {
  if(buffer)vkDestroyBuffer(device,buffer,nullptr);
  if(memory)vkFreeMemory(device,memory,nullptr);
  buffer=VK_NULL_HANDLE;memory=VK_NULL_HANDLE;
 }
public:
 MeshBuffer(VkPhysicalDevice gpu,VkDevice dev,const void* data,VkDeviceSize size,VkBufferUsageFlags usage):device(dev){
  if(!data||!size||size>SIZE_MAX)throw std::invalid_argument("empty or oversized buffer");
  try{
   VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=size;b.usage=usage;b.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
   if(vkCreateBuffer(device,&b,nullptr,&buffer)!=VK_SUCCESS)throw std::runtime_error("create mesh buffer");
   VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,buffer,&req);
   VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(gpu,&p);
   uint32_t type=p.memoryTypeCount;
   const auto flags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
   for(uint32_t i=0;i<p.memoryTypeCount;++i)if((req.memoryTypeBits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags){type=i;break;}
   if(type==p.memoryTypeCount)throw std::runtime_error("no coherent host-visible mesh memory");
   VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=type;
   if(vkAllocateMemory(device,&a,nullptr,&memory)!=VK_SUCCESS)throw std::runtime_error("allocate mesh memory");
   if(vkBindBufferMemory(device,buffer,memory,0)!=VK_SUCCESS)throw std::runtime_error("bind mesh memory");
   void* mapped=nullptr;
   if(vkMapMemory(device,memory,0,size,0,&mapped)!=VK_SUCCESS)throw std::runtime_error("map mesh memory");
   std::memcpy(mapped,data,static_cast<size_t>(size));vkUnmapMemory(device,memory);
  }catch(...){clear();throw;}
 }
 ~MeshBuffer(){clear();}
 MeshBuffer(const MeshBuffer&)=delete;
 MeshBuffer& operator=(const MeshBuffer&)=delete;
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
 MeshBuffers(VkPhysicalDevice gpu,VkDevice dev,const MeshData& m,uint32_t primitiveSize=3):
 vertices(gpu,dev,m.vertices.data(),VkDeviceSize(m.vertices.size())*sizeof(MeshVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT),
 indices(gpu,dev,m.indices.data(),indexBytes(m,primitiveSize),VK_BUFFER_USAGE_INDEX_BUFFER_BIT),
 indexCount(static_cast<uint32_t>(m.indices.size())){}
 void bind(VkCommandBuffer cmd)const{
  VkBuffer v=vertices.get();VkDeviceSize offset=0;
  vkCmdBindVertexBuffers(cmd,0,1,&v,&offset);
  vkCmdBindIndexBuffer(cmd,indices.get(),0,VK_INDEX_TYPE_UINT32);
 }
};
}

#pragma once
#include <vulkan/vulkan.h>
#include <stdexcept>
namespace wcw {
// Image view is borrowed; caller owns image layout transitions and GPU synchronization.
class MeshTextureBinding {
 VkDevice dev;
 VkSampler sampler=VK_NULL_HANDLE;
 VkDescriptorPool pool=VK_NULL_HANDLE;
 void clear() noexcept {
  if(pool)vkDestroyDescriptorPool(dev,pool,nullptr);
  if(sampler)vkDestroySampler(dev,sampler,nullptr);
 }
 static void check(VkResult r,const char* s){if(r!=VK_SUCCESS)throw std::runtime_error(s);}
public:
 VkDescriptorSet set=VK_NULL_HANDLE;
 MeshTextureBinding(VkDevice device,VkDescriptorSetLayout layout,VkImageView view,VkFilter filter=VK_FILTER_NEAREST,uint32_t mipLevels=1,bool trilinear=false,float anisotropy=1.0f):dev(device){
  try{
   if(filter!=VK_FILTER_NEAREST&&filter!=VK_FILTER_LINEAR)throw std::invalid_argument("Unsupported sampler filter");
   VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
   s.magFilter=filter;s.minFilter=filter;s.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
   s.addressModeU=s.addressModeV=s.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
   if(!mipLevels||anisotropy<1.0f)throw std::invalid_argument("Invalid sampler settings");
   s.mipmapMode=trilinear?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST;
   s.maxLod=float(mipLevels-1);s.maxAnisotropy=anisotropy;s.anisotropyEnable=anisotropy>1.0f?VK_TRUE:VK_FALSE;
   check(vkCreateSampler(dev,&s,nullptr,&sampler),"Mesh sampler");
   VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1};
   VkDescriptorPoolCreateInfo p{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};p.maxSets=1;p.poolSizeCount=1;p.pPoolSizes=&size;
   check(vkCreateDescriptorPool(dev,&p,nullptr,&pool),"Mesh descriptor pool");
   VkDescriptorSetAllocateInfo a{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};a.descriptorPool=pool;a.descriptorSetCount=1;a.pSetLayouts=&layout;
   check(vkAllocateDescriptorSets(dev,&a,&set),"Mesh descriptor allocation");
   VkDescriptorImageInfo image{sampler,view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
   VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};w.dstSet=set;w.dstBinding=0;w.descriptorCount=1;w.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;w.pImageInfo=&image;
   vkUpdateDescriptorSets(dev,1,&w,0,nullptr);
  }catch(...){clear();throw;}
 }
 ~MeshTextureBinding(){clear();}
 MeshTextureBinding(const MeshTextureBinding&)=delete;
 MeshTextureBinding& operator=(const MeshTextureBinding&)=delete;
};
}

#pragma once
#include <vulkan/vulkan.h>
#include <stdexcept>
#include <cstdint>
namespace wcw {
class OffscreenTarget {
 VkDevice dev;
 struct Attachment { VkImage image=VK_NULL_HANDLE; VkDeviceMemory memory=VK_NULL_HANDLE; VkImageView view=VK_NULL_HANDLE; };
 Attachment color,depth;
 void release(Attachment& a) noexcept {
  if(a.view)vkDestroyImageView(dev,a.view,nullptr);
  if(a.image)vkDestroyImage(dev,a.image,nullptr);
  if(a.memory)vkFreeMemory(dev,a.memory,nullptr);
 }
 void clear() noexcept {
  if(framebuffer)vkDestroyFramebuffer(dev,framebuffer,nullptr);
  if(pass)vkDestroyRenderPass(dev,pass,nullptr);
  release(depth);release(color);
 }
 static void check(VkResult r,const char* message){if(r!=VK_SUCCESS)throw std::runtime_error(message);}
 void make(VkPhysicalDevice gpu,Attachment& a,VkFormat format,VkImageUsageFlags usage,VkImageAspectFlags aspect){
  VkImageCreateInfo i{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  i.imageType=VK_IMAGE_TYPE_2D;i.format=format;i.extent={width,height,1};i.mipLevels=1;i.arrayLayers=1;i.samples=VK_SAMPLE_COUNT_1_BIT;i.tiling=VK_IMAGE_TILING_OPTIMAL;i.usage=usage;i.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
  check(vkCreateImage(dev,&i,nullptr,&a.image),"Offscreen image");
  VkMemoryRequirements req{};vkGetImageMemoryRequirements(dev,a.image,&req);
  VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(gpu,&p);
  uint32_t t=0;for(;t<p.memoryTypeCount;++t)if((req.memoryTypeBits&(1u<<t))&&(p.memoryTypes[t].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))break;
  if(t==p.memoryTypeCount)throw std::runtime_error("Offscreen memory type");
  VkMemoryAllocateInfo m{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};m.allocationSize=req.size;m.memoryTypeIndex=t;
  check(vkAllocateMemory(dev,&m,nullptr,&a.memory),"Offscreen memory");
  check(vkBindImageMemory(dev,a.image,a.memory,0),"Offscreen bind");
  VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};v.image=a.image;v.viewType=VK_IMAGE_VIEW_TYPE_2D;v.format=format;v.subresourceRange={aspect,0,1,0,1};
  check(vkCreateImageView(dev,&v,nullptr,&a.view),"Offscreen view");
 }
public:
 const uint32_t width,height;
 VkRenderPass pass=VK_NULL_HANDLE;
 VkFramebuffer framebuffer=VK_NULL_HANDLE;
 VkFormat depthFormat=VK_FORMAT_UNDEFINED;
 OffscreenTarget(VkPhysicalDevice gpu,VkDevice device,uint32_t w,uint32_t h,VkImage external=VK_NULL_HANDLE,VkFormat externalFormat=VK_FORMAT_R8G8B8A8_UNORM):dev(device),width(w),height(h){
  try{
   if(!w||!h)throw std::invalid_argument("Empty render target");
   VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(gpu,&props);
   if(w>props.limits.maxFramebufferWidth||h>props.limits.maxFramebufferHeight||w>props.limits.maxImageDimension2D||h>props.limits.maxImageDimension2D)throw std::invalid_argument("Render target exceeds device limits");
   const VkFormat formats[]={VK_FORMAT_D32_SFLOAT,VK_FORMAT_D16_UNORM};
   for(auto f:formats){VkFormatProperties p{};vkGetPhysicalDeviceFormatProperties(gpu,f,&p);if(p.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT){depthFormat=f;break;}}
   if(depthFormat==VK_FORMAT_UNDEFINED)throw std::runtime_error("No supported depth format");
   if(external){
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};v.image=external;v.viewType=VK_IMAGE_VIEW_TYPE_2D;v.format=externalFormat;v.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    check(vkCreateImageView(dev,&v,nullptr,&color.view),"Swapchain view");
   }else make(gpu,color,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
   make(gpu,depth,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
   VkAttachmentDescription a[2]{};
   a[0].format=external?externalFormat:VK_FORMAT_R8G8B8A8_UNORM;a[0].samples=VK_SAMPLE_COUNT_1_BIT;a[0].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;a[0].storeOp=VK_ATTACHMENT_STORE_OP_STORE;a[0].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;a[0].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;a[0].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;a[0].finalLayout=external?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
   a[1]=a[0];a[1].format=depthFormat;a[1].storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;a[1].finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
   VkAttachmentReference c{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},d{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
   VkSubpassDescription sub{};sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=1;sub.pColorAttachments=&c;sub.pDepthStencilAttachment=&d;
   VkSubpassDependency deps[2]{};
   deps[0].srcSubpass=VK_SUBPASS_EXTERNAL;deps[0].dstSubpass=0;deps[0].srcStageMask=external?VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT:VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;deps[0].dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;deps[0].dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
   deps[1].srcSubpass=0;deps[1].dstSubpass=VK_SUBPASS_EXTERNAL;deps[1].srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;deps[1].srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;deps[1].dstStageMask=external?VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT:VK_PIPELINE_STAGE_TRANSFER_BIT;deps[1].dstAccessMask=external?0:VK_ACCESS_TRANSFER_READ_BIT;
   VkRenderPassCreateInfo r{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};r.attachmentCount=2;r.pAttachments=a;r.subpassCount=1;r.pSubpasses=&sub;r.dependencyCount=2;r.pDependencies=deps;
   check(vkCreateRenderPass(dev,&r,nullptr,&pass),"Offscreen render pass");
   VkImageView views[]={color.view,depth.view};
   VkFramebufferCreateInfo f{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};f.renderPass=pass;f.attachmentCount=2;f.pAttachments=views;f.width=w;f.height=h;f.layers=1;
   check(vkCreateFramebuffer(dev,&f,nullptr,&framebuffer),"Offscreen framebuffer");
  }catch(...){clear();throw;}
 }
 ~OffscreenTarget(){clear();}
 OffscreenTarget(const OffscreenTarget&)=delete;
 OffscreenTarget& operator=(const OffscreenTarget&)=delete;
 // Caller waits for previous use before beginning another pass or destroying target.
 void begin(VkCommandBuffer cmd,bool transparent=false,bool editorBackground=false)const{
  VkClearValue values[2]{};values[0].color.float32[3]=transparent?0.f:1.f;values[1].depthStencil.depth=1;
  if(editorBackground){values[0].color.float32[0]=32.f/255;values[0].color.float32[1]=37.f/255;values[0].color.float32[2]=43.f/255;}
  VkRenderPassBeginInfo b{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};b.renderPass=pass;b.framebuffer=framebuffer;b.renderArea.extent={width,height};b.clearValueCount=2;b.pClearValues=values;
  vkCmdBeginRenderPass(cmd,&b,VK_SUBPASS_CONTENTS_INLINE);
 }
 void end(VkCommandBuffer cmd)const{vkCmdEndRenderPass(cmd);}
 VkImage image()const{return color.image;}
};
}

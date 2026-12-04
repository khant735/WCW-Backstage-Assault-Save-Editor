#pragma once
#include <vulkan/vulkan.h>
#include <vector>
#include <algorithm>
#include <stdexcept>
class SwapchainTarget {
 VkDevice dev;
 VkSwapchainKHR chain{};
 VkSemaphore acquired[3]{};
 std::vector<VkSemaphore> finished;
 VkFence frameFence[3]{};
 std::vector<VkImage> images;
 VkExtent2D extent{};
 VkFormat format{};
 bool direct=false;
 static void check(VkResult r){if(r!=VK_SUCCESS&&r!=VK_SUBOPTIMAL_KHR)throw std::runtime_error("Swapchain error "+std::to_string(int(r)));}
 void clear(){for(auto f:frameFence)if(f)vkDestroyFence(dev,f,nullptr);for(auto semaphore:finished)if(semaphore)vkDestroySemaphore(dev,semaphore,nullptr);for(auto a:acquired)if(a)vkDestroySemaphore(dev,a,nullptr);if(chain)vkDestroySwapchainKHR(dev,chain,nullptr);}
public:
 SwapchainTarget(VkPhysicalDevice gpu,VkDevice device,VkSurfaceKHR surface,uint32_t w,uint32_t h,bool vsync=true,bool renderDirect=false):dev(device),direct(renderDirect){
 try{
 VkSurfaceCapabilitiesKHR caps{};check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu,surface,&caps));
 auto usage=direct?VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT:VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 if(!(caps.supportedUsageFlags&usage))throw std::runtime_error("Swapchain usage unsupported");
 uint32_t n=0;check(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&n,nullptr));std::vector<VkSurfaceFormatKHR> formats(n);check(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&n,formats.data()));
 VkSurfaceFormatKHR chosen{};bool found=false;
 for(auto f:formats){if(f.format==VK_FORMAT_UNDEFINED)f.format=VK_FORMAT_B8G8R8A8_UNORM;if(f.format!=VK_FORMAT_B8G8R8A8_UNORM&&f.format!=VK_FORMAT_R8G8B8A8_UNORM)continue;VkFormatProperties p{};vkGetPhysicalDeviceFormatProperties(gpu,f.format,&p);if(p.optimalTilingFeatures&(direct?VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT:VK_FORMAT_FEATURE_BLIT_DST_BIT)){chosen=f;found=true;break;}}
 VkFormatProperties src{};vkGetPhysicalDeviceFormatProperties(gpu,VK_FORMAT_R8G8B8A8_UNORM,&src);
 if(!found||(!direct&&!(src.optimalTilingFeatures&VK_FORMAT_FEATURE_BLIT_SRC_BIT)))throw std::runtime_error("Swapchain blit format unsupported");
 extent=caps.currentExtent;
 if(extent.width==UINT32_MAX)extent={std::clamp(w,caps.minImageExtent.width,caps.maxImageExtent.width),std::clamp(h,caps.minImageExtent.height,caps.maxImageExtent.height)};
 if(!extent.width||!extent.height)throw std::runtime_error("Window minimized");
 VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};ci.surface=surface;ci.minImageCount=caps.minImageCount+1;if(caps.maxImageCount)ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
 format=chosen.format;ci.imageFormat=chosen.format;ci.imageColorSpace=chosen.colorSpace;ci.imageExtent=extent;ci.imageArrayLayers=1;ci.imageUsage=usage;ci.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;ci.preTransform=caps.currentTransform;ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;ci.clipped=VK_TRUE;
 if(!vsync){uint32_t count=0;check(vkGetPhysicalDeviceSurfacePresentModesKHR(gpu,surface,&count,nullptr));std::vector<VkPresentModeKHR> modes(count);check(vkGetPhysicalDeviceSurfacePresentModesKHR(gpu,surface,&count,modes.data()));for(auto mode:{VK_PRESENT_MODE_IMMEDIATE_KHR,VK_PRESENT_MODE_MAILBOX_KHR})if(std::find(modes.begin(),modes.end(),mode)!=modes.end()){ci.presentMode=mode;break;}}
 for(auto a:{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR})if(caps.supportedCompositeAlpha&a){ci.compositeAlpha=a;break;}
 check(vkCreateSwapchainKHR(dev,&ci,nullptr,&chain));check(vkGetSwapchainImagesKHR(dev,chain,&n,nullptr));images.resize(n);check(vkGetSwapchainImagesKHR(dev,chain,&n,images.data()));
 VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};for(auto& a:acquired)check(vkCreateSemaphore(dev,&si,nullptr,&a));finished.resize(images.size());for(auto& semaphore:finished)check(vkCreateSemaphore(dev,&si,nullptr,&semaphore));
 VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};fi.flags=VK_FENCE_CREATE_SIGNALED_BIT;for(auto& f:frameFence)check(vkCreateFence(dev,&fi,nullptr,&f));
 }catch(...){clear();throw;}
 }
 ~SwapchainTarget(){vkDeviceWaitIdle(dev);clear();}
 SwapchainTarget(const SwapchainTarget&)=delete;
 SwapchainTarget& operator=(const SwapchainTarget&)=delete;
 VkExtent2D size()const{return extent;}
 VkFormat colorFormat()const{return format;}
 const std::vector<VkImage>& colorImages()const{return images;}
 uint32_t acquire(uint32_t slot=0){if(slot>=3)throw std::runtime_error("Invalid frame slot");check(vkWaitForFences(dev,1,&frameFence[slot],VK_TRUE,UINT64_MAX));uint32_t index=0;check(vkAcquireNextImageKHR(dev,chain,UINT64_MAX,acquired[slot],VK_NULL_HANDLE,&index));return index;}
 void record(VkCommandBuffer cmd,uint32_t index,VkImage source,uint32_t w,uint32_t h){
 VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};b.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;b.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;b.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=images.at(index);b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&b);
 VkImageBlit region{};region.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};region.dstSubresource=region.srcSubresource;region.srcOffsets[1]={int32_t(w),int32_t(h),1};region.dstOffsets[1]={int32_t(extent.width),int32_t(extent.height),1};
 vkCmdBlitImage(cmd,source,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,b.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region,VK_FILTER_NEAREST);
 b.oldLayout=b.newLayout;b.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=0;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,0,nullptr,1,&b);
 }
 void present(VkQueue queue,VkCommandBuffer cmd,uint32_t index,uint32_t slot=0){
 if(slot>=3)throw std::runtime_error("Invalid frame slot");
 VkPipelineStageFlags stage=direct?VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT:VK_PIPELINE_STAGE_TRANSFER_BIT;VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO};sub.waitSemaphoreCount=1;sub.pWaitSemaphores=&acquired[slot];sub.pWaitDstStageMask=&stage;sub.commandBufferCount=1;sub.pCommandBuffers=&cmd;sub.signalSemaphoreCount=1;sub.pSignalSemaphores=&finished.at(index);check(vkResetFences(dev,1,&frameFence[slot]));check(vkQueueSubmit(queue,1,&sub,frameFence[slot]));
 VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};p.waitSemaphoreCount=1;p.pWaitSemaphores=&finished.at(index);p.swapchainCount=1;p.pSwapchains=&chain;p.pImageIndices=&index;check(vkQueuePresentKHR(queue,&p));
 }
};

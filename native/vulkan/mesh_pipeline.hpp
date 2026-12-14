#pragma once
#include "mesh_buffers.hpp"
#include "texture_filter.hpp"
#include <cstddef>
#include <fstream>
#include <string>
namespace wcw {
class MeshPipeline {
 VkDevice dev;
 VkShaderModule load(const std::string& path){
  std::ifstream f(path,std::ios::binary|std::ios::ate);
  if(!f)throw std::runtime_error("Cannot open "+path);
  auto n=f.tellg();
  if(n<20||n>16*1024*1024||static_cast<size_t>(n)%4)throw std::runtime_error("Invalid SPIR-V size");
  std::vector<uint32_t> words(static_cast<size_t>(n)/4);
  f.seekg(0);if(!f.read(reinterpret_cast<char*>(words.data()),static_cast<std::streamsize>(n))||words[0]!=0x07230203)throw std::runtime_error("Invalid SPIR-V");
  VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};ci.codeSize=words.size()*4;ci.pCode=words.data();
  VkShaderModule m=VK_NULL_HANDLE;
  if(vkCreateShaderModule(dev,&ci,nullptr,&m)!=VK_SUCCESS)throw std::runtime_error("Shader module creation failed");
  return m;
 }
 void clear() noexcept {
  if(pipeline)vkDestroyPipeline(dev,pipeline,nullptr);
  if(layout)vkDestroyPipelineLayout(dev,layout,nullptr);
  if(descriptors)vkDestroyDescriptorSetLayout(dev,descriptors,nullptr);
 }
public:
 VkDescriptorSetLayout descriptors=VK_NULL_HANDLE;
 VkPipelineLayout layout=VK_NULL_HANDLE;
 VkPipeline pipeline=VK_NULL_HANDLE;
 // Caller supplies a compatible render pass with one color and one depth attachment.
 MeshPipeline(VkDevice device,VkRenderPass pass,const std::string& directory,VkPrimitiveTopology topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,bool filtered=false):dev(device){
  VkShaderModule vs=VK_NULL_HANDLE,fs=VK_NULL_HANDLE;
  try{
   VkDescriptorSetLayoutBinding binding{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
   VkDescriptorSetLayoutCreateInfo d{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};d.bindingCount=1;d.pBindings=&binding;
   if(vkCreateDescriptorSetLayout(dev,&d,nullptr,&descriptors)!=VK_SUCCESS)throw std::runtime_error("Descriptor layout");
   VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,68};
   VkPipelineLayoutCreateInfo l{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};l.setLayoutCount=1;l.pSetLayouts=&descriptors;l.pushConstantRangeCount=1;l.pPushConstantRanges=&push;
   if(vkCreatePipelineLayout(dev,&l,nullptr,&layout)!=VK_SUCCESS)throw std::runtime_error("Pipeline layout");
   vs=load(directory+"/mesh.vert.spv");fs=load(directory+(filtered?"/mesh_filter.frag.spv":"/mesh.frag.spv"));
   VkPipelineShaderStageCreateInfo stages[2]{};
   stages[0].sType=stages[1].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
   stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=vs;stages[0].pName="main";
   stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=fs;stages[1].pName="main";
   VkVertexInputBindingDescription vb{0,sizeof(MeshVertex),VK_VERTEX_INPUT_RATE_VERTEX};
   VkVertexInputAttributeDescription attrs[]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(MeshVertex,position)},{1,0,VK_FORMAT_R32G32_SFLOAT,offsetof(MeshVertex,uv)},{2,0,VK_FORMAT_R8G8B8A8_UNORM,offsetof(MeshVertex,rgba)},{3,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(MeshVertex,atlasRect)},{4,0,VK_FORMAT_R32_UINT,offsetof(MeshVertex,addressMode)}};
   VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};vi.vertexBindingDescriptionCount=1;vi.pVertexBindingDescriptions=&vb;vi.vertexAttributeDescriptionCount=5;vi.pVertexAttributeDescriptions=attrs;
   VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=topology;
   VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};vp.viewportCount=1;vp.scissorCount=1;
   VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};rs.polygonMode=VK_POLYGON_MODE_FILL;rs.cullMode=VK_CULL_MODE_NONE;rs.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;rs.lineWidth=1;
   VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
   VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};ds.depthTestEnable=VK_TRUE;ds.depthWriteEnable=VK_TRUE;ds.depthCompareOp=VK_COMPARE_OP_LESS_OR_EQUAL;
   VkPipelineColorBlendAttachmentState attachment{};attachment.colorWriteMask=15;
   VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};cb.attachmentCount=1;cb.pAttachments=&attachment;
   VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
   VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};dyn.dynamicStateCount=2;dyn.pDynamicStates=states;
   VkGraphicsPipelineCreateInfo p{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};p.stageCount=2;p.pStages=stages;p.pVertexInputState=&vi;p.pInputAssemblyState=&ia;p.pViewportState=&vp;p.pRasterizationState=&rs;p.pMultisampleState=&ms;p.pDepthStencilState=&ds;p.pColorBlendState=&cb;p.pDynamicState=&dyn;p.layout=layout;p.renderPass=pass;
   if(vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&p,nullptr,&pipeline)!=VK_SUCCESS)throw std::runtime_error("Graphics pipeline");
   vkDestroyShaderModule(dev,vs,nullptr);vkDestroyShaderModule(dev,fs,nullptr);
  }catch(...){if(vs)vkDestroyShaderModule(dev,vs,nullptr);if(fs)vkDestroyShaderModule(dev,fs,nullptr);clear();throw;}
 }
 ~MeshPipeline(){clear();}
 MeshPipeline(const MeshPipeline&)=delete;
 MeshPipeline& operator=(const MeshPipeline&)=delete;
 // Call inside compatible render pass; caller owns synchronization and descriptor lifetime.
 void draw(VkCommandBuffer cmd,const MeshBuffers& mesh,VkDescriptorSet texture,const float* mvp,uint32_t width,uint32_t height,bool picking=false,TextureFilter filter=TextureFilter::Nearest,const MeshBuffer* vertexOverride=nullptr)const{
  VkViewport vp{0,0,float(width),float(height),0,1};VkRect2D sc{{0,0},{width,height}};
  vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
  vkCmdSetViewport(cmd,0,1,&vp);vkCmdSetScissor(cmd,0,1,&sc);
  vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&texture,0,nullptr);
  vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,64,mvp);
  uint32_t pick=texture_filter_flags(picking,filter);vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,64,4,&pick);
  mesh.bind(cmd,vertexOverride);vkCmdDrawIndexed(cmd,mesh.indexCount,1,0,0,0);
 }
};
}

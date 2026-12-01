#include <glslang/Public/ShaderLang.h>
#include <glslang/Public/ResourceLimits.h>
#include <glslang/SPIRV/GlslangToSpv.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

int main(int argc,char** argv){
 if(argc!=3){std::cerr<<"Usage: WCWShaderCompiler input.vert|frag output.spv\n";return 2;}
 std::string input=argv[1],output=argv[2];
 const bool vert=input.size()>=5&&input.substr(input.size()-5)==".vert";
 const bool frag=input.size()>=5&&input.substr(input.size()-5)==".frag";
 if(!vert&&!frag){std::cerr<<"Unknown shader stage\n";return 2;}
 std::ifstream f(input,std::ios::binary);
 if(!f){std::cerr<<"Cannot open shader: "<<input<<"\n";return 2;}
 std::string source((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
 if(source.empty()){std::cerr<<"Empty shader\n";return 2;}
 if(!glslang::InitializeProcess()){std::cerr<<"glslang initialization failed\n";return 1;}
 int result=1;
 do{
  EShLanguage stage=vert?EShLangVertex:EShLangFragment;
  glslang::TShader shader(stage);
  const char* src=source.c_str();
  shader.setStrings(&src,1);
  shader.setEnvInput(glslang::EShSourceGlsl,stage,glslang::EShClientVulkan,100);
  shader.setEnvClient(glslang::EShClientVulkan,glslang::EShTargetVulkan_1_0);
  shader.setEnvTarget(glslang::EShTargetSpv,glslang::EShTargetSpv_1_0);
  if(!shader.parse(GetDefaultResources(),450,false,static_cast<EShMessages>(EShMsgSpvRules | EShMsgVulkanRules))){
   std::cerr<<"GLSL compilation failed:\n"<<shader.getInfoLog()<<"\n"<<shader.getInfoDebugLog()<<"\n";break;
  }
  glslang::TProgram program;
  program.addShader(&shader);
  if(!program.link(static_cast<EShMessages>(EShMsgSpvRules | EShMsgVulkanRules))){
   std::cerr<<"GLSL linking failed:\n"<<program.getInfoLog()<<"\n";break;
  }
  auto* intermediate=program.getIntermediate(stage);
  if(!intermediate){std::cerr<<"Missing compiler intermediate\n";break;}
  std::vector<unsigned int> spirv;
  glslang::SpvOptions options;
  glslang::GlslangToSpv(*intermediate,spirv,&options);
  if(spirv.empty()){std::cerr<<"No SPIR-V generated\n";break;}
  std::ofstream out(output,std::ios::binary|std::ios::trunc);
  out.write(reinterpret_cast<const char*>(spirv.data()),static_cast<std::streamsize>(spirv.size()*sizeof(unsigned int)));
  if(!out){std::cerr<<"Cannot write SPIR-V output\n";break;}
  std::cout<<"Compiled "<<input<<" -> "<<output<<" ("<<spirv.size()*4<<" bytes)\n";
  result=0;
 }while(false);
 glslang::FinalizeProcess();
 return result;
}

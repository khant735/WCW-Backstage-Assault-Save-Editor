#version 450
layout(set=0,binding=0) uniform sampler2D atlas;
layout(location=0) in vec2 texcoord;
layout(location=1) in vec4 modulation;
layout(location=0) out vec4 color;
layout(location=2) flat in uint vertex_id;
layout(push_constant) uniform Transform { mat4 mvp; uint picking; } transform;
layout(location=3) flat in vec4 rect;
layout(location=4) flat in uint mode;
void main(){
 vec2 coord=texcoord;
 if(mode!=0u){vec2 halfPixel=0.5/vec2(textureSize(atlas,0));vec2 local=mode==2u?fract(texcoord):clamp(texcoord,0.0,1.0);coord=clamp(rect.xy+local*rect.zw,rect.xy+halfPixel,rect.xy+rect.zw-halfPixel);}
 vec4 texel=texture(atlas,coord);
 if(texel.a==0.0)discard;
 if(transform.picking!=0u){color=vec4(float(vertex_id&255u),float((vertex_id>>8u)&255u),float((vertex_id>>16u)&255u),255.0)/255.0;return;}
 color=vec4(clamp(texel.rgb*modulation.rgb*(255.0/128.0),0.0,1.0),texel.a*modulation.a);
}

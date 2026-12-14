#version 450
layout(set=0,binding=0) uniform sampler2D atlas;
layout(location=0) in vec2 texcoord;
layout(location=1) in vec4 modulation;
layout(location=2) flat in uint vertex_id;
layout(location=3) flat in vec4 rect;
layout(location=4) flat in uint mode;
layout(location=0) out vec4 color;
layout(push_constant) uniform Transform { mat4 mvp; uint flags; } transform;

// The atlas rectangle describes the current material, not its neighbours.
// Clamp every individual tap, including the cubic kernel's outer taps.
vec4 sampleTexel(ivec2 p,ivec2 lo,ivec2 hi){
 return texelFetch(atlas,clamp(p,lo,hi),0);
}
vec4 premultiply(vec4 p){return vec4(p.rgb*p.a,p.a);}
vec4 cubicWeights(float t){
 float t2=t*t,t3=t2*t;
 // Catmull-Rom interpolating cubic (a=-0.5).
 return vec4(-0.5*t+t2-0.5*t3,
             1.0-2.5*t2+1.5*t3,
             0.5*t+2.0*t2-1.5*t3,
             -0.5*t2+0.5*t3);
}
vec4 bilinearSample(vec2 pos,ivec2 lo,ivec2 hi){
 ivec2 base=ivec2(floor(pos));
 vec2 f=fract(pos);
 vec4 a=mix(premultiply(sampleTexel(base,lo,hi)),
            premultiply(sampleTexel(base+ivec2(1,0),lo,hi)),f.x);
 vec4 b=mix(premultiply(sampleTexel(base+ivec2(0,1),lo,hi)),
            premultiply(sampleTexel(base+ivec2(1,1),lo,hi)),f.x);
 return mix(a,b,f.y);
}
vec4 bicubicSample(vec2 pos,ivec2 lo,ivec2 hi){
 ivec2 base=ivec2(floor(pos));
 vec4 wx=cubicWeights(fract(pos.x)),wy=cubicWeights(fract(pos.y));
 vec4 result=vec4(0.0);
 for(int y=0;y<4;++y)for(int x=0;x<4;++x){
  result+=premultiply(sampleTexel(base+ivec2(x-1,y-1),lo,hi))*wx[x]*wy[y];
 }
 return result;
}
void main(){
 ivec2 size=textureSize(atlas,0);
 ivec2 lo=ivec2(0),hi=size-ivec2(1);
 vec2 coord=texcoord;
 if(mode!=0u){
  lo=clamp(ivec2(round(rect.xy*vec2(size))),ivec2(0),hi);
  hi=clamp(ivec2(round((rect.xy+rect.zw)*vec2(size)))-ivec2(1),lo,hi);
  vec2 local=mode==2u?fract(texcoord):clamp(texcoord,0.0,1.0);
  coord=rect.xy+local*rect.zw;
 }
 vec2 pos=clamp(coord*vec2(size),vec2(lo)+0.5,vec2(hi)+0.5)-0.5;
 vec4 nearest=sampleTexel(ivec2(floor(pos+0.5)),lo,hi);
 // Preserve the original binary cutout mask (hair, fringe, accessories).
 // Transparent neighbours contribute no colour to filtered opaque texels.
 if(nearest.a==0.0)discard;
 if((transform.flags&1u)!=0u){
  color=vec4(float(vertex_id&255u),float((vertex_id>>8u)&255u),float((vertex_id>>16u)&255u),255.0)/255.0;
  return;
 }
 uint filterMode=(transform.flags>>1u)&3u;
 vec3 rgb=nearest.rgb;
 if(filterMode!=0u){
  vec4 filtered=filterMode==2u?bicubicSample(pos,lo,hi):bilinearSample(pos,lo,hi);
  if(filtered.a>0.00001)rgb=clamp(filtered.rgb/filtered.a,0.0,1.0);
 }
 color=vec4(clamp(rgb*modulation.rgb*(255.0/128.0),0.0,1.0),nearest.a*modulation.a);
}

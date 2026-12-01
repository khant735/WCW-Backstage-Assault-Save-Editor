#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 rgba;
layout(location=3) in vec4 atlasRect;
layout(location=4) in uint addressMode;
layout(location=3) flat out vec4 rect;
layout(location=4) flat out uint mode;
layout(location=0) out vec2 texcoord;
layout(location=1) out vec4 modulation;
layout(location=2) flat out uint vertex_id;
layout(push_constant) uniform Transform { mat4 mvp; uint picking; } transform;
void main(){gl_Position=transform.mvp*vec4(position,1.0);texcoord=uv;rect=atlasRect;mode=addressMode;modulation=rgba;vertex_id=uint(gl_VertexIndex)/3u+1u;}

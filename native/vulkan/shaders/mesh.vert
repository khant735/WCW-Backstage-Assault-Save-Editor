#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 rgba;
layout(location=0) out vec2 texcoord;
layout(location=1) out vec4 modulation;
layout(push_constant) uniform Transform { mat4 mvp; } transform;
void main(){gl_Position=transform.mvp*vec4(position,1.0);texcoord=uv;modulation=rgba;}

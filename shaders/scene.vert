#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 coord;
layout(location=3) in mat4 model;
layout(location=0) uniform mat4 vp;
out vec3 P,N;
out vec2 uv;
void main(){
    P=(model*vec4(position,1)).xyz;
    N=normalize(mat3(model)*normal);
    uv=coord;
    gl_Position=vp*vec4(P,1);
}

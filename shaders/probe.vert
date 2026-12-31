#version 450 core
#include "probe_data.glsl"
layout(location=0) uniform mat4 vp;
layout(location=4) uniform vec3 eye;
layout(location=5) uniform float radius;
out vec3 plane;
flat out int index;
void main(){
    index=gl_InstanceID;
    vec3 p=probes[index].position.xyz;
    vec3 z=normalize(eye-p);
    vec3 x=normalize(cross(abs(z.y)>.99?vec3(1,0,0):vec3(0,1,0),z));
    vec3 y=cross(z,x);
    plane=p+radius*(x*float((gl_VertexID&1)*2-1)+y*float((gl_VertexID>>1)*2-1));
    gl_Position=vp*vec4(plane,1);
}

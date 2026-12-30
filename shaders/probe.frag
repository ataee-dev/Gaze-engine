#version 450 core
#include "probe_data.glsl"
layout(location=0) uniform mat4 vp;
layout(location=4) uniform vec3 eye;
layout(location=5) uniform float radius;
in vec3 plane;
flat in int index;
layout(location=0) out vec4 color;
void main(){
    vec4 center=probes[index].position;
    vec3 d=normalize(plane-eye),o=eye-center.xyz;
    float b=dot(d,o),det=b*b-dot(o,o)+radius*radius;
    if(det<0. || b>0.)discard;
    vec3 hit=eye+d*(-b-sqrt(det));
    vec3 n=normalize(hit-center.xyz);
    vec4 clip=vp*vec4(hit,1);
    gl_FragDepth=.5+.5*clip.z/clip.w;
    vec3 c=probeSample(index,n).rgb;
    if(center.w==0.)c=vec3(.8,0,0);
    else if(dot(n,-d)<.4)c=center.w==2.?vec3(.1,1,.4):vec3(.65);
    color=vec4(c,1);
}

#version 450 core
layout(binding=2) uniform sampler2D hdr;
layout(location=0) uniform mat4 invVP;
layout(location=4) uniform vec3 eye;
in vec2 coord;
out vec4 color;
layout(location=17) uniform vec4 solar;
#include "air.glsl"
#include "clouds.glsl"
void main(){
    vec4 farPoint=invVP*vec4(coord*2.-1.,.98,1);
    vec3 d=normalize(farPoint.xyz/farPoint.w-eye);
    float az=atan(d.x,-d.z);
    vec2 uv=vec2(.638+az*.159155,.532-asin(d.y)*.31831);
    vec3 c=texture(hdr,uv).rgb*.16*vec3(1.,.89,.8);
    float angle=distance(d,normalize(vec3(-.18,.18,-1.)));
    c+=vec3(1.,.54,.18)*(.015/(.013+angle*angle)+5.*exp(-angle*50.));
    c=mix(c,skyScatter(d,solar.xyz),.10);
    color=vec4(cloudLayer(c,eye,d,solar.xyz,solar.w,0.,1.),1.);
}

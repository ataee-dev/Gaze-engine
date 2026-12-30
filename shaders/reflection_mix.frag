#version 450 core
layout(binding=0) uniform sampler2D opaque;
layout(binding=1) uniform sampler2D filtered;
layout(binding=2) uniform sampler2D fallback;
layout(binding=3) uniform sampler2D response;
layout(binding=4) uniform sampler2D reveal;
layout(location=0) uniform bool transparent;
layout(location=1) uniform bool debugView;
out vec4 color;
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy);
    vec4 hit=texelFetch(filtered,p,0);
    vec3 base=texelFetch(opaque,p,0).rgb;
    float k=hit.a*(transparent?texelFetch(reveal,p,0).r:1.);
    vec3 old=texelFetch(fallback,p,0).rgb;
    vec3 gain=texelFetch(response,p,0).rgb;
    vec3 delta=k*(hit.rgb*gain-old);
    color=vec4(debugView?vec3(k):max(base+delta,vec3(0)),1);
}

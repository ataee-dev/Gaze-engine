#version 450 core
layout(binding=0) uniform sampler2D frame;
out vec2 edges;
float luma(ivec2 p) {
    vec3 c=texelFetch(frame,clamp(p,ivec2(0),textureSize(frame,0)-1),0).rgb;
    float l=dot(c,vec3(.2126,.7152,.0722));
    return sqrt(max(0.,l)/(1.+max(0.,l)));
}
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy),x=ivec2(1,0),y=ivec2(0,1);
    float v=luma(p),l=luma(p-x),b=luma(p-y);
    vec2 delta=abs(v-vec2(l,b));
    float local=max(max(delta.x,delta.y),max(abs(v-luma(p+x)),abs(v-luma(p+y))));
    local=max(local,max(abs(l-luma(p-2*x)),abs(b-luma(p-2*y))));
    edges=step(vec2(max(.055,.5*local)),delta);
}

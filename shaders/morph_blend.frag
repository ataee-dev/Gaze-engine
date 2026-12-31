#version 450 core
layout(binding=0) uniform sampler2D frame;
layout(binding=1) uniform sampler2D weights;
in vec2 coord;
out vec4 color;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy),size=textureSize(frame,0);
    ivec2 x=ivec2(1,0),y=ivec2(0,1);
    vec4 here=texelFetch(weights,p,0);
    vec2 horizontal=vec2(here.x,p.x+1<size.x?texelFetch(weights,p+x,0).y:0.);
    vec2 vertical=vec2(here.z,p.y+1<size.y?texelFetch(weights,p+y,0).w:0.);
    bool h=max(horizontal.x,horizontal.y)>max(vertical.x,vertical.y);
    vec2 axis=vec2(h?x:y)/vec2(size);
    vec2 a=h?horizontal:vertical;
    vec3 c=texture(frame,coord).rgb;
    color=vec4(c*(1.-a.x-a.y)+texture(frame,coord-axis).rgb*a.x+texture(frame,coord+axis).rgb*a.y,1.);
}

#version 450 core
layout(binding=0) uniform sampler2D accum;
layout(binding=1) uniform sampler2D reveal;
layout(location=0) out vec4 color;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy);
    vec4 sum=texelFetch(accum,p,0);
    float alpha=1.-texelFetch(reveal,p,0).r;
    if(alpha<=0. || sum.a<=0.)discard;
    color=vec4(sum.rgb/sum.a,alpha);
}

#version 450 core
layout(binding=0) uniform sampler2D presentFrame;
layout(binding=1) uniform sampler2D history;
layout(binding=2) uniform sampler2D motion;
layout(binding=3) uniform sampler2D oldDepth;
layout(location=0) uniform float sharpening;
in vec2 coord;
out vec4 color;
float metres(float z){return 126./(1400.-z*1399.91);}
void main(){
    ivec2 px=ivec2(gl_FragCoord.xy),sz=textureSize(motion,0);
    vec4 delta=texelFetch(motion,px,0);
    vec2 uv=coord-delta.xy;
    vec3 now=texelFetch(presentFrame,px,0).rgb;
    if(delta.w<.5||any(lessThanEqual(uv,vec2(0)))||any(greaterThanEqual(uv,vec2(1)))){
        color=vec4(now,1);return;
    }
    float old=metres(texelFetch(oldDepth,ivec2(uv*vec2(sz)),0).r);
    if(abs(old-delta.z)>max(.06,.018*old)){color=vec4(now,1);return;}
    vec3 lo=now,hi=now,avg=vec3(0);
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        vec3 s=texelFetch(presentFrame,clamp(px+ivec2(x,y),ivec2(0),sz-1),0).rgb;
        lo=min(lo,s);hi=max(hi,s);avg+=s/9.;
    }
    vec3 prior=clamp(texture(history,uv).rgb,lo,hi);
    float weight=.87-.52*smoothstep(.002,.04,length(delta.xy))-.27*smoothstep(.08,.4,length(prior-now));
    color=vec4(clamp(mix(now,prior,weight)+sharpening*(now-avg),lo,hi),1.);
}

#version 450 core
layout(binding=0) uniform sampler2D currentHit;
layout(binding=1) uniform sampler2D depth;
layout(binding=2) uniform sampler2D geometry;
layout(binding=3) uniform sampler2D motion;
layout(binding=4) uniform sampler2D history;
layout(binding=5) uniform sampler2D previousDepth;
layout(location=0) uniform bool valid;
layout(location=1) uniform int filtering; // raw, screen, world
in vec2 coord;
out vec4 filtered;
float metres(float z){return 126./(1400.-1399.91*z);}
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy),size=textureSize(currentHit,0);
    vec4 now=texelFetch(currentHit,p,0);
    filtered=now;
    // A miss must retain the environment instead of reusing a stale hit.
    if(now.a<=0. || filtering==0)return;
    vec4 g=texelFetch(geometry,p,0);
    float z=metres(texelFetch(depth,p,0).r);
    vec3 lo=now.rgb,hi=lo,sum=vec3(0);
    float mass=0.;
    int radius=filtering==2?clamp(int(1.+g.w*10.),1,4):1;
    for(int y=-radius;y<=radius;++y)for(int x=-radius;x<=radius;++x) {
        ivec2 at=clamp(p+ivec2(x,y),ivec2(0),size-1);
        vec4 tap=texelFetch(currentHit,at,0);
        vec4 other=texelFetch(geometry,at,0);
        if(tap.a<=0.||dot(g.xyz,other.xyz)<.96||abs(g.w-other.w)>.08)continue;
        float dz=abs(metres(texelFetch(depth,at,0).r)-z);
        float limit=.02+.015*z;
        if(dz>limit)continue;
        lo=min(lo,tap.rgb);hi=max(hi,tap.rgb);
        float w=tap.a*(x==0 && y==0?1.:.11+.8*g.w);
        if(filtering==2) {
            // Trace noise grows with the sampled lobe. Keep neighbouring
            // surfaces separate even when their depths are almost equal.
            float sigma=max(.58,float(radius)*.72);
            float dn=max(0.,1.-dot(g.xyz,other.xyz));
            w=tap.a*exp(-.5*float(x*x+y*y)/(sigma*sigma)-dn*55.-2.*dz/limit);
        }
        sum+=w*tap.rgb;mass+=w;
    }
    filtered.rgb=sum/max(mass,.00001);
    if(!valid)return;
    vec4 delta=texelFetch(motion,p,0);
    vec2 prev=coord-delta.xy;
    if(delta.w<.5||any(lessThanEqual(prev,vec2(0)))||any(greaterThanEqual(prev,vec2(1))))return;
    float oldZ=metres(texelFetch(previousDepth,ivec2(prev*vec2(size)),0).r);
    if(abs(oldZ-delta.z)>max(.025,.01*oldZ))return;
    vec4 old=texture(history,prev);
    float similarity=1.-smoothstep(.12,.6,length(old.rgb-filtered.rgb)/(.2+length(filtered.rgb)));
    if(filtering==2) {
        float noise=smoothstep(.08,.31,g.w);
        float agreement=1.-smoothstep(.35,2.1,length(old.rgb-filtered.rgb)/(.32+length(filtered.rgb)));
        similarity=mix(similarity,agreement,noise);
    }
    float weight=.84*similarity*min(old.a,now.a)*(1.-smoothstep(.01,.08,length(delta.xy)));
    filtered.rgb=mix(filtered.rgb,clamp(old.rgb,lo,hi),weight);
}

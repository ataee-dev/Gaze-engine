#version 450 core
layout(binding=0) uniform sampler2D presentFrame;
layout(binding=1) uniform sampler2D history;
layout(binding=2) uniform sampler2D motion;
layout(binding=3) uniform sampler2D oldDepth;
layout(binding=4) uniform sampler2D currentDepth;
layout(binding=5) uniform sampler2D transmittance;
layout(location=0) uniform vec4 jitter; // current and previous projection offsets in UV
layout(location=1) uniform ivec4 flags; // history, transparent queue, upscale, diagnostic
layout(location=2) uniform mat4 skyReprojection;
in vec2 coord;
out vec4 color;
float metres(float z){return 126./(1400.-z*1399.91);}
vec3 packYCoCg(vec3 c){
    float y=dot(c,vec3(.25,.5,.25));
    return vec3(y,.5*(c.r-c.b),.5*c.g-.25*(c.r+c.b))/(1.+y);
}
vec3 unpackYCoCg(vec3 c){
    return max(vec3(0),vec3(c.x+c.y-c.z,c.x+c.z,c.x-c.y-c.z)/max(.00002,1.-c.x));
}
// Catmull-Rom history reconstruction using five bilinear fetches. Skipping
// the four corner lobes is compensated by renormalizing the remaining weights.
vec3 historyRGB(vec2 uv) {
    vec2 grid=vec2(textureSize(history,0)),p=uv*grid;
    vec2 a=floor(p-.5)+.5,t=p-a;
    vec2 left=-.5*t*(1.-t)*(1.-t),right=-.5*t*t*(1.-t);
    vec2 mid=1.-left-right;
    vec2 c=(a+t*(.5+t*(2.-1.5*t))/mid)/grid;
    vec2 low=(a-1.)/grid,high=(a+2.)/grid;
    vec3 rgb=textureLod(history,c,0.).rgb*(mid.x*mid.y);
    rgb+=textureLod(history,vec2(low.x,c.y),0.).rgb*(left.x*mid.y);
    rgb+=textureLod(history,vec2(high.x,c.y),0.).rgb*(right.x*mid.y);
    rgb+=textureLod(history,vec2(c.x,low.y),0.).rgb*(mid.x*left.y);
    rgb+=textureLod(history,vec2(c.x,high.y),0.).rgb*(mid.x*right.y);
    return max(vec3(0.),rgb/(mid.x+mid.y-mid.x*mid.y));
}
void main() {
    ivec2 size=textureSize(presentFrame,0);
    vec2 sampleUV=clamp(coord+jitter.xy,vec2(0),vec2(.999999));
    ivec2 px=ivec2(sampleUV*size);
    vec3 current=flags.z!=0?texture(presentFrame,sampleUV).rgb:texelFetch(presentFrame,px,0).rgb;
    vec3 now=packYCoCg(max(current,vec3(0)));
    vec3 lo=now,hi=now,mean=vec3(0),squares=vec3(0);
    vec3 filtered=vec3(0);
    float total=0.;
    vec2 samplePhase=sampleUV*size-vec2(px)-.5;
    // Dilate the nearest motion at subpixel foreground silhouettes.
    ivec2 owner=px;
    float depth=texelFetch(currentDepth,px,0).r,front=depth,back=depth;
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        ivec2 p=clamp(px+ivec2(x,y),ivec2(0),size-1);
        vec3 s=packYCoCg(max(texelFetch(presentFrame,p,0).rgb,vec3(0)));
        // Reconstruct the unjittered pixel centre from the actual sample locations.
        vec2 d=vec2(x,y)-samplePhase;
        float weight=exp2(-4.75*dot(d,d));
        filtered+=weight*s;
        total+=weight;
        lo=min(lo,s);hi=max(hi,s);mean+=s/9.;squares+=s*s/9.;
        float z=texelFetch(currentDepth,p,0).r;
        back=max(z,back);
        if(z<front && abs(x)+abs(y)==1){front=z;owner=p;}
    }
    vec4 delta=texelFetch(motion,owner,0);
    if(front>=1.) {
        vec4 old=skyReprojection*vec4(sampleUV*2.-1.,1.,1.);
        delta=vec4(sampleUV-(old.xy/max(.000001,old.w)*.5+.5),1400.,float(old.w>0.));
    }
    vec2 velocity=delta.xy-jitter.xy+jitter.zw;
    vec2 uv=coord-velocity;
    vec2 oldTex=uv+jitter.zw;
    bool valid=flags.x!=0 && delta.w>.001 && all(greaterThanEqual(min(uv,oldTex),vec2(0.))) &&
               all(lessThan(max(uv,oldTex),vec2(1.)));
    float speed=length(velocity*size);
    ivec2 outputSize=textureSize(history,0);
    float previous=valid?texelFetch(history,clamp(ivec2(uv*outputSize),ivec2(0),outputSize-1),0).a:0.;
    float stable=1.-smoothstep(.65,2.,max(speed,previous));
    // Negative alpha is a short lifetime for stationary subpixel coverage.
    // Once either surface moves appreciably alpha records speed instead.
    float protection=stable>.95?max(0.,-previous-1.):0.;
    bool silhouette=metres(back)>metres(front)*1.06;
    if(silhouette && stable>.95)protection=3.;
    float reactive=clamp(1.-delta.w,0.,1.);
    if(flags.y!=0)reactive=max(reactive,1.-texelFetch(transmittance,px,0).r);
    if(valid){
        float z=texelFetch(oldDepth,ivec2(oldTex*size),0).r;
        float old=metres(z);
        bool sameDepth=front>=1.?z>=1.:abs(old-delta.z)<=max(.025,.013*old);
        // A thin foreground wire may cover the adjacent jittered sample
        // instead of the central one. Retain its history only for slow motion
        // and a matching depth in the previous footprint.
        if(!sameDepth && stable>.5) {
            ivec2 at=ivec2(oldTex*size);
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++) {
                float neighbour=texelFetch(oldDepth,clamp(at+ivec2(i,j),ivec2(0),size-1),0).r;
                float z0=metres(neighbour);
                if(front>=1.?neighbour>=1.:abs(z0-delta.z)<=max(.025,.013*z0))sameDepth=true;
            }
        }
        valid=sameDepth || (stable>.95 && (previous<0. || silhouette));
    }
    if(flags.x!=0)now=filtered/total;
    vec3 result=flags.x!=0?unpackYCoCg(now):current;
    if(valid && flags.w==0) {
        vec3 prior=packYCoCg(historyRGB(uv));
        // Variance clipping along the ray through the neighbourhood box.
        vec3 sigma=sqrt(max(vec3(0.),squares-mean*mean));
        vec3 extent=(1.45+stable)*sigma+.00025;
        vec3 low=max(lo,mean-extent),high=min(hi,mean+extent);
        vec3 center=.5*(low+high),halfSize=max(.5*(high-low),vec3(.00001));
        vec3 offset=prior-center,relative=abs(offset/halfSize);
        float excursion=max(relative.x,max(relative.y,relative.z));
        vec3 clipped=center+offset/max(1.,excursion);
        // Keep evidence for thin silhouettes when the current footprint
        // misses them completely. Never extend the lifetime past three frames.
        prior=mix(clipped,prior,protection>0. && !silhouette?.9:0.);
        float disagreement=abs(prior.x-now.x);
        reactive=max(reactive,(1.-stable)*smoothstep(.15,.55,disagreement));
        float w=mix(.935,.67,smoothstep(.4,16.,speed))*(1.-reactive);
        result=unpackYCoCg(mix(now,prior,w));
    }
    if(flags.w==1)result=vec3(.5+clamp(velocity*vec2(size)*.035,vec2(-.5),vec2(.5)),delta.w);
    if(flags.w==2)result=vec3(float(!valid),reactive,float(valid)*(1.-reactive));
    color=vec4(result,protection>0.?-protection:min(speed,4096.));
}

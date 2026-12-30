#version 450 core
#define GAZE_EMITTERS 1
layout(binding=1) uniform sampler2D depthTex;
layout(binding=2) uniform sampler2D geometry;
layout(binding=4) uniform sampler2D response;
layout(location=0) uniform mat3 toWorld;
layout(location=3) uniform float focalLength;
layout(location=4) uniform int sampleLimit;
layout(location=5) uniform vec2 jitter;
layout(location=6) uniform vec3 eye;
layout(location=7) uniform int nodeCount;
layout(location=8) uniform vec2 environment;
layout(location=9) uniform vec3 sh[9];
layout(location=18) uniform float scramble;
in vec2 coord;
out vec4 hit;
#include "view_position.glsl"
#include "microfacet.glsl"
#include "photometry.glsl"
struct Bounds {vec4 low,high;};
struct Triangle {vec4 p,u,v,n0,n1,n2,base,glow,f0;};
layout(std430,binding=0) readonly buffer BVH {Bounds nodes[];};
layout(std430,binding=4) readonly buffer SurfaceData {Triangle triangles[];};
struct Intersection {float t;int id;vec2 uv;};
Intersection trace(vec3 origin,vec3 d,float distanceLimit,bool anyHit) {
    Intersection best=Intersection(distanceLimit,-1,vec2(0));
    vec3 inv=mix(vec3(-1),vec3(1),greaterThanEqual(d,vec3(0)))/max(abs(d),vec3(1.e-16));
    int i=0;
    while(i<nodeCount) {
        Bounds node=nodes[i];
        vec3 a=(node.low.xyz-origin)*inv,b=(node.high.xyz-origin)*inv;
        vec3 near=min(a,b),far=max(a,b);
        int link=int(node.low.w);
        if(max(max(near.x,near.y),max(near.z,0.))>min(min(far.x,far.y),min(far.z,best.t))) {
            i=link>0?link:i+1;
            continue;
        }
        ++i;
        if(link>0)continue;
        for(int j=0;j<int(node.high.w);++j) {
            int k=-link-1+j;
            vec3 u=triangles[k].u.xyz,v=triangles[k].v.xyz;
            vec3 h=cross(d,v),o=origin-triangles[k].p.xyz;
            float det=dot(h,u);
            if(abs(det)<1.e-9)continue;
            if(triangles[k].f0.w>0. && dot(triangles[k].n0.xyz,d)>=0.)continue;
            // Reject outside the first barycentric slab before fetching
            // the remaining intersection terms or shading the candidate.
            float first=dot(o,h)/det;
            if(first<0. || first>1.)continue;
            vec3 q=cross(o,u);
            vec2 uv=vec2(first,dot(d,q)/det);
            float t=dot(v,q)/det;
            if(uv.y<0. || uv.x+uv.y>1. || t<=.00005 || t>=best.t)continue;
            best=Intersection(t,k,uv);
            if(anyHit)return best;
        }
    }
    return best;
}
vec3 directBSDF(Triangle f,vec3 n,vec3 v,vec3 l) {
    vec3 h=normalize(v+l);
    float nl=max(dot(n,l),0.),nv=max(.001,dot(n,v));
    vec3 spec=fresnel(mix(f.f0.rgb,f.base.rgb,f.base.a),max(dot(v,h),0.));
    return nl*((1.-spec)*(1.-f.base.a)*f.base.rgb/pi+
               ggx(max(dot(n,h),0.),nv,nl,f.glow.w)*spec);
}
vec3 shade(Intersection h,vec3 p,vec3 view) {
    Triangle f=triangles[h.id];
    vec3 n=normalize(f.n0.xyz*(1.-h.uv.x-h.uv.y)+f.n1.xyz*h.uv.x+f.n2.xyz*h.uv.y);
    if(dot(n,view)<0.)n=-n;
    vec3 irradiance=sh[0]+sh[1]*n.x+sh[2]*n.y+sh[3]*n.z+sh[4]*n.x*n.y+
        sh[5]*n.y*n.z+sh[6]*n.z*n.x+sh[7]*(n.x*n.x-n.z*n.z)+sh[8]*(3.*n.y*n.y-1.);
    vec3 result=f.glow.rgb+environment.y*max(vec3(.02),irradiance)*f.base.rgb*(1.-f.base.a)*(1.-f.f0.rgb);
    vec3 origin=p+.0008*n;
    for(int i=environment.x>0.?-1:0;i<lightConfig.x;++i) {
        vec3 l=normalize(vec3(-.72,.39,-.56)),power=vec3(1.,.62,.31)*5.2*environment.x;
        float limit=1400.;
        if(i>=0) {
            Emitter e=emitters[i];
            int type=int(e.powerType.w);
            power=e.powerType.rgb;
            l=-e.axisOuter.xyz;
            if(type!=0) {
                vec3 delta=e.positionRange.xyz-p;
                float r2=max(.0001,dot(delta,delta));
                limit=sqrt(r2);
                l=delta/limit;
                if(e.positionRange.w>0.) {
                    float q=r2/(e.positionRange.w*e.positionRange.w);
                    if(q>=1.)continue;
                    power*=1.-q*q;
                }
                if(type==2) {
                    float cone=clamp((dot(-l,e.axisOuter.xyz)-e.axisOuter.w)/max(1.e-7,e.params.x-e.axisOuter.w),0.,1.);
                    power*=cone*cone;
                }
                if(type==3)power*=max(0.,dot(-l,e.axisOuter.xyz))*4.*e.rightWidth.w*e.upHeight.w;
                power*=luminousIntensity(e,-l)/(r2+e.params.z);
            }
        }
        if(dot(n,l)<=0. || dot(power,power)<=0.)continue;
        if(trace(origin,l,limit-.001,true).id<0) result+=power*directBSDF(f,n,view,l);
    }
    return result;
}
// Sample the GGX visible normal distribution in the frame of the reflector.
vec3 reflectedDirection(vec3 v,vec3 n,float alpha,vec2 u) {
    vec3 t=normalize(cross(n,abs(n.z)<.99?vec3(0,0,1):vec3(1,0,0)));
    mat3 frame=mat3(t,cross(n,t),n);
    vec3 vh=normalize((transpose(frame)*v)*vec3(alpha,alpha,1.));
    vec3 a=vh.z>.999999?vec3(1,0,0):normalize(vec3(-vh.y,vh.x,0));
    float angle=6.2831853*u.y;
    vec2 q=sqrt(u.x)*vec2(cos(angle),sin(angle));
    q.y=mix(sqrt(max(0.,1.-q.x*q.x)),q.y,.5+.5*vh.z);
    vec3 h=q.x*a+q.y*cross(vh,a)+sqrt(max(0.,1.-dot(q,q)))*vh;
    return reflect(-v,frame*normalize(vec3(alpha*h.xy,max(0.,h.z))));
}
void main() {
    hit=vec4(0);
    ivec2 q=ivec2(gl_FragCoord.xy),sz=textureSize(depthTex,0);
    vec4 g=texelFetch(geometry,q,0);
    vec3 gain=texelFetch(response,q,0).rgb;
    if(g.w>=.65 || dot(g.xyz,g.xyz)<.5 || max(max(gain.r,gain.g),gain.b)<.008)return;
    vec3 p=positionAt(q,sz);
    p.xy-=2.*jitter*vec2(sz)*(-p.z)/(float(sz.y)*focalLength);
    vec3 n=normalize(g.xyz),v=normalize(-toWorld*p);
    if(dot(n,v)<=.001)return;
    vec3 start=eye+toWorld*p+max(.0008,-p.z*.00005)*n;
    int count=g.w<.085?1:sampleLimit;
    float phase=fract(52.982*fract(dot(vec2(q),vec2(.06711056,.00583715)))+scramble);
    float covered=0.;
    vec3 sum=vec3(0);
    for(int j=0;j<count;++j) {
        vec2 u=vec2((float(j)+.5)/float(count),fract(phase+.61803399*float(j)));
        vec3 d=reflectedDirection(v,n,g.w*g.w,u);
        if(dot(n,d)<=0.)continue;
        Intersection h=trace(start,d,1400.,false);
        if(h.id<0)continue;
        sum+=shade(h,start+d*h.t,-d);
        covered+=1.;
    }
    if(covered>0.)hit=vec4(sum/covered,covered/float(count)*(1.-smoothstep(.45,.65,g.w)));
}

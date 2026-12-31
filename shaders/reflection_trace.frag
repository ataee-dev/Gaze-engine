#version 450 core
layout(binding=0) uniform sampler2D scene;
layout(binding=1) uniform sampler2D depthTex;
layout(binding=2) uniform sampler2D geometry;
layout(binding=3) uniform sampler2D hierarchy;
layout(binding=4) uniform sampler2D response;
layout(location=0) uniform mat3 normalToView;
layout(location=3) uniform float focalLength;
layout(location=4) uniform int stepLimit;
layout(location=5) uniform vec2 jitter;
in vec2 coord;
out vec4 hit;
#include "view_position.glsl"
vec2 project(vec3 p,vec2 size) {
    return .5+jitter+.5*focalLength*vec2(size.y/size.x,1.)*p.xy/(-p.z);
}
void main() {
    hit=vec4(0);
    ivec2 q=ivec2(gl_FragCoord.xy),sz=textureSize(depthTex,0);
    vec4 g=texelFetch(geometry,q,0);
    vec3 gain=texelFetch(response,q,0).rgb;
    if(g.w>=.63 || dot(g.xyz,g.xyz)<.5 || max(max(gain.r,gain.g),gain.b)<.008)return;
    vec2 size=vec2(sz);
    vec3 p=positionAt(q,sz);
    p.xy-=2.*jitter*size*(-p.z)/(size.y*focalLength);
    vec3 n=normalize(normalToView*g.xyz),v=normalize(p);
    if(dot(n,v)>=-.002)return;
    vec3 r=reflect(v,n);
    float eps=max(.0025,-p.z*.35/(size.y*focalLength));
    vec3 a=p+n*eps+r*eps;
    float lengthLimit=r.z>0.?min(75.,(-a.z-.091)/r.z):75.;
    if(lengthLimit<=.02)return;
    vec3 b=a+r*lengthLimit;
    vec2 start=project(a,size),delta=project(b,size)-start;
    float span=length(delta*size);
    if(span<2.)return;
    vec2 inv=sign(delta)/max(abs(delta),vec2(1.e-9));
    vec2 side=step(vec2(0),delta);
    vec2 z=1./vec2(-a.z,-b.z);
    float t=1.5/span;
    int level=0,cap=min(7,textureQueryLevels(hierarchy)-1);
    // Travel to the next projected cell boundary in ray order. Reciprocal
    // depth is linear in screen t. Descend only when a cell can contain a hit.
    for(int i=0;i<stepLimit && t<1.;++i) {
        vec2 st=start+delta*t;
        if(any(lessThanEqual(st,vec2(0)))||any(greaterThanEqual(st,vec2(1))))return;
        ivec2 tileSize=max(sz>>level,ivec2(1));
        ivec2 tile=clamp(ivec2(st*vec2(tileSize)),ivec2(0),tileSize-1);
        vec2 edge=(vec2(tile)+side)/vec2(tileSize);
        vec2 bound=mix((edge-start)*inv,vec2(2),lessThan(abs(delta),vec2(1.e-9)));
        float next=min(1.,max(t,min(bound.x,bound.y)));
        float z0=1./mix(z.x,z.y,t),z1=1./mix(z.x,z.y,next);
        float sceneZ=texelFetch(hierarchy,tile,level).r;
        if(max(z0,z1)>=sceneZ) {
            if(level>0){--level;continue;}
            float thickness=.04+.008*sceneZ;
            float error=max(0.,min(z0,z1)-sceneZ);
            if(error>thickness)return;
            vec3 hitN=normalToView*texelFetch(geometry,tile,0).xyz;
            float facing=-dot(hitN,r);
            if(facing<=.01 || length((st-coord)*size)<2.) {
                if(t*span>4.)return;
                t=next+.02/span;
                continue;
            }
            float distanceHit=length(positionAt(tile,sz)-p);
            vec2 border=min(st,1.-st);
            float confidence=smoothstep(.002,.075,min(border.x,border.y))*
                (1.-smoothstep(.2,.63,g.w))*(1.-smoothstep(.35,1.,error/thickness))*
                smoothstep(.01,.18,facing)*(1.-smoothstep(45.,75.,distanceHit));
            if(confidence<=0.)return;
            // A depth-gated cone footprint bounds blur across thin occluders.
            float radius=clamp(.24*focalLength*size.y*g.w*g.w*distanceHit/sceneZ,.5,28.);
            vec3 sum=texelFetch(scene,tile,0).rgb;
            float mass=1.;
            for(int j=0;j<12;++j) {
                float angle=float(j)*2.3999632;
                vec2 stepPx=radius*sqrt((float(j)+.5)/12.)*vec2(cos(angle),sin(angle));
                ivec2 uv=clamp(tile+ivec2(round(stepPx)),ivec2(0),sz-1);
                float diff=abs(texelFetch(hierarchy,uv,0).r-sceneZ);
                float w=1.-smoothstep(thickness,4.*thickness,diff);
                sum+=w*texelFetch(scene,uv,0).rgb;mass+=w;
            }
            hit=vec4(sum/mass,confidence);
            return;
        }
        t=next+.02/span;
        level=min(cap,level+1);
    }
}

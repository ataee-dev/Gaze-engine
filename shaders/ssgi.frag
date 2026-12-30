#version 450 core
layout(binding=4) uniform sampler2D diffuseResponse;
layout(binding=1) uniform sampler2D depthTex;
layout(binding=2) uniform sampler2D geometry;
layout(binding=3) uniform sampler2D indirectLight;
layout(location=4) uniform mat3 normalToView;
layout(location=7) uniform float focalLength;
in vec2 coord;
out vec4 color;
#include "view_position.glsl"

// Short-range screen-space diffuse transfer. Reuse the irradiance attachment,
// excluding visible lamp emission and specular highlights. Estimate the solid
// angle of a depth sample from its projected area and reject hidden segments.
vec3 gatherDiffuse(ivec2 q,ivec2 size) {
    if(texelFetch(depthTex,q,0).r>=1.)return vec3(0);
    vec4 receiver=texelFetch(diffuseResponse,q,0);
    if(receiver.a==0.)return vec3(0);
    vec3 n=normalize(normalToView*texelFetch(geometry,q,0).xyz);
    vec3 p=positionAt(q,size);
    float focal=.5*focalLength*float(size.y);
    float radius=min(float(size.y)*.35,1.35*focal/(-p.z));
    if(radius<2.)return vec3(0);
    const int count=32;
    vec3 energy=vec3(0);
    float coverage=0.;
    for(int i=0;i<count;++i) {
        float s=(float(i)+.5)/float(count);
        float phi=2.399963*float(i)+6.283185*fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
        ivec2 pixel=q+ivec2(round(vec2(cos(phi),sin(phi))*radius*s));
        if(any(lessThan(pixel,ivec2(0)))||any(greaterThanEqual(pixel,size)))continue;
        if(texelFetch(depthTex,pixel,0).r>=1.)continue;
        vec3 sampleP=positionAt(pixel,size);
        vec3 offset=sampleP-p;
        float d2=dot(offset,offset);
        if(d2<.0004||d2>2.25)continue;
        vec3 wi=offset*inversesqrt(d2);
        vec3 hitN=normalToView*texelFetch(geometry,pixel,0).xyz;
        float cosine=max(dot(n,wi),0.)*max(dot(hitN,-wi),0.);
        if(cosine<=0.)continue;
        float visibility=1.;
        for(int j=1;j<=3;++j) {
            vec3 along=mix(p,sampleP,float(j)*.25);
            ivec2 mid=ivec2(.5*vec2(size)+along.xy*focal/(-along.z));
            float delta=positionAt(mid,size).z-along.z;
            visibility*=1.-smoothstep(.01,.08,delta);
        }
        float projection=max(.15,dot(hitN,normalize(-sampleP)));
        float metres=radius*sampleP.z/focal;
        float w=2.*s*metres*metres*cosine*visibility/(float(count)*projection*d2);
        w=min(w,.08)*(1.-smoothstep(.5,2.25,d2));
        energy+=w*texelFetch(indirectLight,pixel,0).rgb;
        coverage+=w;
    }
    return receiver.rgb*energy/max(1.,coverage);
}

void main() {
    ivec2 size=textureSize(depthTex,0),q=ivec2(coord*vec2(size));
    color=vec4(gatherDiffuse(q,size),-positionAt(q,size).z);
}

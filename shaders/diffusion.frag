#version 450 core
layout(binding=0) uniform sampler2D radiance;
layout(binding=1) uniform sampler2D depth;
layout(binding=2) uniform sampler2D source;
layout(location=0) uniform float focalPixels;
layout(location=1) uniform int taps;
out vec4 color;
float metres(ivec2 p) {
    return .09/(1.-texelFetch(depth,p,0).x*(1.-.09/1400.));
}
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy),size=textureSize(source,0);
    color=texelFetch(radiance,p,0);
    vec4 center=texelFetch(source,p,0);
    if(center.a<=0.)return;
    float z=metres(p);
    float sigma=center.a*focalPixels/z;
    if(sigma<.35)return;
    // A normalized Gaussian profile in the local tangent plane. Integrate
    // using equal-probability annuli, rejecting unrelated depths and media.
    vec3 sum=center.rgb;
    float mass=1.;
    vec2 dir=vec2(1,0);
    for(int i=1;i<taps;++i) {
        dir=mat2(-.73736888,.67549029,-.67549029,-.73736888)*dir;
        float r=sqrt(-2.*log(1.-(float(i)+.5)/float(taps)));
        ivec2 q=p+ivec2(round(sigma*dir*r));
        if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,size)))continue;
        vec4 s=texelFetch(source,q,0);
        if(s.a!=center.a)continue;
        float dz=(metres(q)-z)/center.a;
        float w=exp(-.5*dz*dz);
        sum+=w*s.rgb;
        mass+=w;
    }
    color.rgb=max(vec3(0),color.rgb+sum/mass-center.rgb);
}

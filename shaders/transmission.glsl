#ifdef GAZE_TRANSMISSION
#ifndef GAZE_CONTACT
layout(location=0) uniform mat4 vp;
#endif
#ifndef GAZE_DRIVE_VOLUME
layout(binding=5) uniform sampler2D transmissionMask;
layout(binding=6) uniform sampler2D thicknessMask;
#else
// The driving shader uses the same units for waves and tire tracks on other draws.
#define transmissionMask waves
#define thicknessMask tracks
#endif
layout(location=354) uniform vec4 lens; // weight, IOR, local thickness, samples
layout(location=355) uniform vec4 attenuation; // absorption /m and texture flags
layout(location=356) uniform vec4 volumeRows[4];
in float thicknessScale;
vec2 volumeUV(int slot) {
    vec4 x=volumeRows[slot],y=volumeRows[slot+1];
    vec2 p=x.w>0.?uv1:parallaxUV(uv);
    return vec2(dot(x.xy,p)+x.z,dot(y.xy,p)+y.z);
}
float interfaceFresnel(float c,float ct,float eta) {
    float rs=(c-eta*ct)/max(.00001,c+eta*ct);
    float rp=(eta*c-ct)/max(.00001,eta*c+ct);
    return .5*(rs*rs+rp*rp);
}
// Parallel-sided slab. Project the refracted exit point onto the same
// camera and reject samples that lie on the foreground side of the glass.
vec3 volumeLight(vec3 normal,vec3 V,vec3 base,float rough,float metal) {
    transmissionWeight=0.;
    if(lens.x<=0. || lens.y<1. || metal>=1.)return vec3(0);
    int flags=int(attenuation.w);
    float weight=lens.x;
    float thickness=lens.z*thicknessScale;
    if((flags&1)!=0)weight*=texture(transmissionMask,volumeUV(0)).r;
    if((flags&2)!=0)thickness*=texture(thicknessMask,volumeUV(2)).g;
    transmissionWeight=clamp(weight,0.,1.);
    vec3 n=dot(normal,V)<0.?-normal:normal;
    float mu=clamp(dot(n,V),0.,1.);
    vec3 direction=refract(-V,n,1./lens.y);
    float inside=max(.00001,-dot(direction,n));
    float path=thickness/inside;
    float front=linearDepth(gl_FragCoord.z);
    vec2 screen=gl_FragCoord.xy/resolution;
    float back=linearDepth(textureLod(opaqueDepth,screen,0.).x);
    float gap=max(0.,back-front);
    vec4 exitClip=vp*vec4(P+direction*path,1.);
    vec2 center=exitClip.xy/max(.0001,exitClip.w)*.5+.5;
    if(exitClip.w<=0. || any(greaterThan(abs(center-.5),vec2(.5))))center=screen;
    vec2 border=min(center,1.-center);
    center=mix(screen,center,smoothstep(.0,.034,min(border.x,border.y)));
    // A rough microfacet interface spreads a cone on the background. The
    // projected footprint grows with the actual receiver separation.
    float spread=rough*rough*abs(1.-1./lens.y)*min(1.,gap/max(front,.01));
    float focal=.5*length(vec3(vp[0][1],vp[1][1],vp[2][1]));
    float radius=min(.145,spread*focal);
    int count=radius*resolution.y<.55?1:int(lens.w);
    // Match the footprint of each disk sample to its share of the cone.
    // Avoid aliasing the distant background on rough panes.
    float mip=max(0.,log2(max(1.,radius*resolution.y*1.55/sqrt(float(count)))));
    vec3 sum=vec3(0.);
    float normalization=0.;
    for(int i=0;i<count;++i) {
        float a=float(i)*2.39996323;
        float q=float(i)/float(count);
        vec2 shift=vec2(cos(a),sin(a))*sqrt(q)*radius*vec2(resolution.y/resolution.x,1.);
        vec2 st=center+shift;
        if(any(greaterThan(abs(st-.5),vec2(.5))))continue;
        float z=linearDepth(textureLod(opaqueDepth,st,0.).r);
        if(z<=front+.0004)continue;
        float w=exp(-2.*q);
        sum+=w*textureLod(opaqueColor,st,mip).rgb;
        normalization+=w;
    }
    vec3 light=normalization>0.?sum/normalization:textureLod(opaqueColor,screen,0.).rgb;
    float f=interfaceFresnel(mu,inside,lens.y);
    // Effective transmittance for two interfaces, including internal bounces.
    vec3 tr=exp(-max(attenuation.rgb,vec3(0.))*path);
    vec3 throughput=(1.-f)*(1.-f)*tr/max(vec3(.00001),1.-f*f*tr*tr);
    return light*throughput*base*transmissionWeight*(1.-metal);
}
#endif

#version 450 core
// World-space, front-to-back emission and extinction in plume coordinates.
// The camera depth buffer caps the integral, even when the eye enters the volume.
layout(binding=0) uniform sampler2D depthTex;
layout(binding=1) uniform sampler3D field;
layout(binding=2) uniform sampler2D scene;
layout(location=0) uniform mat4 unproject;
layout(location=4) uniform mat4 local;
layout(location=8) uniform vec3 eye;
layout(location=9) uniform vec4 controls; // time, burst phase, gain, turbulence
layout(location=10) uniform vec4 windSeed;
layout(location=11) uniform ivec2 quality; // style, steps
layout(location=12) uniform vec3 tint;
in vec2 coord;
out vec4 color;
float noise3(vec3 p){
    vec3 f=fract(p);
    return textureLod(field,(floor(p)+f*f*(3.-2.*f)+.5)/64.,0.).r-.5;
}
float fbm(vec3 p) {
    float a=noise3(p);
    p=p.yzx*2.08+17.6;
    a+=.54*noise3(p);
    p=p.zxy*2.04+13.;
    a+=.27*noise3(p)+.14*noise3(p*2.13)+.074*noise3(p*4.32);
    return a;
}
void main() {
    float depth=texture(depthTex,coord).r;
    vec4 world=unproject*vec4(coord*2.-1.,depth*2.-1.,1.);
    vec3 eyeLocal=(local*vec4(eye,1)).xyz;
    vec3 ray=(local*vec4(world.xyz/world.w-eye,0)).xyz;
    float limit=length(ray);
    ray/=max(limit,1e-6);
    vec3 inv=1./mix(ray,vec3(1e-7),lessThan(abs(ray),vec3(1e-7)));
    vec3 a=(vec3(-2.,-.3,-2.)-eyeLocal)*inv,b=(vec3(2.,4.,2.)-eyeLocal)*inv;
    vec3 lo=min(a,b),hi=max(a,b);
    float t=max(max(lo.x,lo.y),max(lo.z,0.)),stop=min(min(hi.x,hi.y),min(hi.z,limit));
    if(stop<=t)discard;
    int style=quality.x;
    float time=controls.x,phase=controls.y,swirl=controls.w;
    float stride=(stop-t)/float(quality.y);
    t+=stride*fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.005837))));
    vec3 radiance=vec3(0);
    float trans=1.,haze=0.;
    bool jet=style==6,flare=style==3,smoke=style==2;
    vec3 advect=vec3(windSeed.w,-time*(jet?6.:smoke?.71:1.75),windSeed.w*.7);
    for(int i=0;i<quality.y && trans>.009;i++,t+=stride) {
        vec3 p=eyeLocal+t*ray;
        float y=p.y;
        p.xz-=windSeed.xz*y*y*.115;
        if(flare) p.y-=.53;
        float radial=length(p.xz);
        if(!flare && y<-.03)continue;
        float size=flare?.2+1.24*sqrt(phase):jet?.38+.09*y:smoke?.47+.22*y:.75-.19*y;
        if(radial>size+.55)continue;
        vec3 q=p+advect;
        vec3 warp=vec3(noise3(q*1.72),noise3(q.zxy*1.97+11.),noise3(q.yzx*2.32+8.));
        float n=fbm((q+warp*.45*swirl)*vec3(3.65,jet?1.7:2.55,3.65));
        float edge=(1.-smoothstep(3.,3.98,y))*(1.-smoothstep(1.43,1.95,radial));
        float strength=0.;
        vec3 source=vec3(0);
        if(jet) {
            float core=max(0.,1.-radial/size+n*.39*swirl);
            float diamonds=pow(.5+.5*cos(y*7.2+n*1.8),3.);
            strength=core*core*(1.-.24*y)*8.;
            source=mix(vec3(.24,.38,2.4),tint,core)*(.35+diamonds*2.+7.*exp(-5.*y));
            haze+=stride*(n+.2)*(1.-smoothstep(0.,1.3,radial));
        } else {
            float dist=flare?length(p*vec3(1,.86,1)):radial;
            float d=size-dist+n*.83*swirl;
            if(flare)d+=.21*swirl*noise3(5.*normalize(p+vec3(.001)));
            float hot=smoke?0.:flare?1.22-2.*phase+n*.73:.09+.8*d+.23*n-.128*y;
            float cloud=smoke?d:flare?d*.75:(.24+.14*y-radial+n*.6)*smoothstep(.48,1.65,y);
            float density=smoothstep(.04,.44,cloud);
            float shade=exp(-2.8*max(0.,cloud+.34*noise3(q*3.1+vec3(-1,1,0))));
            vec3 ash=mix(vec3(.025,.033,.052),smoke?tint:vec3(.25,.235,.22),shade);
            strength=density*3.9;
            source=ash;
            if(!smoke) {
                float flame=smoothstep(.01,.17,hot)*smoothstep(-.16,.19,d);
                vec3 blackbody=vec3(1.,.112,.008)*smoothstep(0.,.34,hot)+
                    vec3(1.,.52,.05)*smoothstep(.3,.78,hot)+vec3(1.,.86,.52)*smoothstep(.75,1.32,hot);
                float fire=flame*(.45+hot*4.);
                source=mix(ash,blackbody*tint*max(.1,hot)*4.,flame);
                strength+=fire;
            }
        }
        float opacity=1.-exp(-max(0.,strength)*edge*stride);
        radiance+=trans*opacity*source;
        trans*=1.-opacity;
    }
    float gain=controls.z*(flare?1.-smoothstep(.5,1.,phase):1.);
    vec3 delta=jet?texture(scene,coord+vec2(haze,-haze)*.008).rgb-texture(scene,coord).rgb:vec3(0);
    color=vec4((radiance+delta*trans)*gain,(1.-trans)*min(gain,1.));
}

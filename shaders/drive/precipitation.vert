#version 450 core
#define GAZE_PRECIPITATION
#define GAZE_EMITTERS
#define GAZE_LOCAL_SHADOWS
#include "deposition.glsl"
#include "photometry.glsl"
#include "local_shadow.glsl"
layout(location=0) uniform mat4 projection;
layout(location=4) uniform mat4 shadowView;
layout(location=8) uniform vec3 eye;
layout(location=9) uniform vec4 sunlight; // source direction, intensity
layout(location=10) uniform vec4 conditions; // wind, visibility, pixel angle, day
layout(location=11) uniform ivec3 streams; // cells per axis, rain count, snow count
layout(binding=3) uniform sampler2DShadow solarDepth;
out vec2 st;
out vec4 tint;
flat out int kind;
vec3 incident(vec3 p,vec3 ray,bool flake) {
    vec3 coord=(shadowView*vec4(p,1.)).xyz*.5+.5;
    float sun=any(greaterThan(abs(coord-.5),vec3(.5)))?1.:textureLod(solarDepth,vec3(coord.xy,coord.z-.0004),0.);
    float forward=pow(max(0.,dot(ray,sunlight.xyz)),6.);
    vec3 energy=mix(vec3(.032,.051,.095),vec3(.49,.57,.65),conditions.w);
    energy+=sunlight.w*sun*vec3(1.,.92,.81)*(.14+.8*forward);
    for(int i=0;i<lightConfig.x;++i) {
        Emitter e=emitters[i];
        int type=int(e.powerType.w);
        vec3 delta=e.positionRange.xyz-p;
        float d2=max(dot(delta,delta),.0025),range=e.positionRange.w;
        if(type!=0 && range>0. && d2>=range*range)continue;
        vec3 toLight=type==0?-e.axisOuter.xyz:delta*inversesqrt(d2);
        float attenuation=type==0?1.:1./(d2+e.params.z);
        if(type!=0 && range>0.)attenuation*=1.-pow(d2/(range*range),2.);
        float mu=dot(-toLight,e.axisOuter.xyz);
        if(type==2)attenuation*=pow(clamp((mu-e.axisOuter.w)/max(.00001,e.params.x-e.axisOuter.w),0.,1.),2.);
        if(type==3)attenuation*=4.*e.rightWidth.w*e.upHeight.w*max(0.,mu);
        if(e.params.w!=0.)attenuation*=emitterVisibility(e,p,toLight);
        float lobe=flake?.24:.08+1.4*pow(max(0.,dot(ray,toLight)),5.);
        energy+=e.powerType.rgb*(lobe*attenuation*luminousIntensity(e,-toLight));
    }
    return energy;
}
void main() {
    gl_Position=vec4(2.,2.,2.,1.);
    int id=gl_InstanceID;
    bool flake=id>=streams.y && id<streams.y+streams.z;
    int splash=id>=streams.y+streams.z?1+(id-streams.y-streams.z)/(streams.x*streams.x):0;
    id=id%(streams.x*streams.x);
    vec2 cell=floor(eye.xz*4.)-float(streams.x/2)+vec2(id%streams.x,id/streams.x);
    if(flake)cell+=vec2(.314,.562);
    float intensity=flake?drops.y:drops.x;
    if(streamHash(cell+22.9)>=intensity)return;
    vec3 flow=rainStream(cell);
    float seed=streamHash(cell+12.44);
    float speed=mix(1.05,2.1,seed);
    if(flake) {
        float phase=drops.w*speed/14.+streamHash(cell+.932);
        flow.xy=(cell+vec2(seed,streamHash(cell+8.54)))*.25;
        flow.z=fract(phase);
    }
    vec4 hit=exposedSurface(flow.xy);
    if(hit.w<.01)return;
    vec3 p=vec3(flow.x,hit.z+.009,flow.y);
    float age=flow.z-.92;
    float width,extent,alpha;
    vec3 axis=vec3(0,1,0);
    if(flake) {
        float t=1.-flow.z;
        float a=drops.w*(.84+seed)+34.*seed;
        p.y+=14.*t;
        p.xz+=t*vec2(-3.2,1.33)*conditions.x+.27*min(1.,t*12.)*vec2(cos(a),sin(1.35*a));
        width=extent=.008+.019*seed;
        alpha=.89*smoothstep(0.,.14,flow.z)*smoothstep(0.,.015,t);
        kind=1;
    } else if(splash>0) {
        if(age<0. || hit.w<.63)return;
        float angle=seed*6.2831853+float(splash)*2.39996;
        float v=.58+.5*streamHash(cell+float(splash));
        p.y+=age*(v-4.905*age);
        if(p.y<=hit.z)return;
        p.xz+=vec2(cos(angle),sin(angle))*(age*(.49+.32*seed));
        width=.005;extent=.009;
        alpha=.76*(1.-age/.24);
        kind=1;
    } else {
        if(age>=0.)return;
        vec3 v=vec3(-2.9*conditions.x,16.3,1.2*conditions.x);
        p-=age*v;
        axis=normalize(v);
        width=.0038;extent=.065+.067*seed;
        alpha=.48*smoothstep(.0,.08,flow.z)*smoothstep(.0,.01,-age);
        kind=0;
    }
    vec4 blocker=exposedSurface(p.xz);
    if(blocker.w>0. && blocker.z>p.y+.006)return;
    float d=distance(eye,p);
    float fade=smoothstep(.32,1.1,d)*(1.-smoothstep(.64,1.,d/(float(streams.x)*.125)));
    if(fade<=0.)return;
    vec3 ray=(p-eye)/d;
    vec3 right=cross(ray,axis);
    right=dot(right,right)>.00001?normalize(right):vec3(1,0,0);
    if(kind==1)axis=normalize(cross(right,ray));
    float radius=max(width,conditions.z*d*.78);
    st=vec2(gl_VertexID%2,gl_VertexID/2)*2.-1.;
    tint=vec4(incident(p,ray,flake),alpha*fade*exp(-conditions.y*d)*(width/radius));
    gl_Position=projection*vec4(p+right*st.x*radius+axis*st.y*max(extent,radius),1.);
}

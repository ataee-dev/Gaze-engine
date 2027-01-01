#version 450 core
// Birth index, not frame index, seeds the trajectory. Seeking has no warmup.
layout(location=0) uniform mat4 vp;
layout(location=4) uniform mat4 root;
layout(location=8) uniform vec4 positionArea;
layout(location=9) uniform vec4 velocitySpread;
layout(location=10) uniform vec4 gravityFloor;
layout(location=11) uniform vec4 windBounce;
layout(location=12) uniform vec4 clockRate;
layout(location=13) uniform vec4 shape;
layout(location=14) uniform ivec4 flags;
layout(location=15) uniform vec3 birth;
layout(location=16) uniform vec3 death;
layout(location=17) uniform vec2 resolution;
out vec2 uv;
out vec4 paint;
out float eyeDepth;
flat out int kind;
uint state;
float random() {
    state=state*747796405u+2891336453u;
    uint w=((state>>((state>>28u)+4u))^state)*277803737u;
    return float((w>>22u)^w)/4294967296.;
}
void main() {
    int k=flags.z-gl_InstanceID;
    state=uint(flags.x)*1580030173u+uint(k);
    float age=clockRate.x-(flags.y>0?0.:float(k)/clockRate.y);
    float u=clamp(age/clockRate.z,0.,1.);
    vec3 o=positionArea.xyz;
    o.xz+=(vec2(random(),random())*2.-1.)*positionArea.w;
    vec3 v=velocitySpread.xyz+(vec3(random(),random(),random())*2.-1.)*velocitySpread.w+windBounce.xyz;
    vec3 g=gravityFloor.xyz;
    vec3 p=o+age*v+.5*age*age*g;
    vec3 dir=v+age*g;
    kind=flags.w;
    float after=-1.;
    if(windBounce.w>=0. && p.y<gravityFloor.w) {
        float h=max(o.y-gravityFloor.w,0.);
        float impact=sqrt(max(0.,v.y*v.y-2.*g.y*h));
        float hit=g.y<-.00001?(impact+v.y)/(-g.y):h/max(.0001,-v.y);
        after=max(0.,age-hit);
        float speed=impact*windBounce.w;
        for(int i=0;i<4 && speed>.001 && g.y<-.00001;i++){
            float flight=-2.*speed/g.y;
            if(after<flight)break;
            after-=flight; speed*=windBounce.w;
        }
        p.y=gravityFloor.w+max(0.,speed*after+.5*g.y*after*after);
        dir.y=speed+g.y*after;
    }
    if(kind==9)p.xz+=.18*vec2(sin(3.*age+float(k)),cos(age*2.1+float(k)));
    vec4 center=vp*root*vec4(p,1.);
    vec4 tip=vp*root*vec4(p+.01*dir,1.);
    vec2 axis=(tip.xy*center.w-center.xy*tip.w)*resolution;
    axis=length(axis)<1e-7?vec2(0,1):normalize(axis);
    uv=vec2((gl_VertexID&1)*2-1,((gl_VertexID>>1)&1)*2-1);
    float width=shape.x*(.62+.6*random()),stretch=shape.y;
    if(kind==7)width*=1.+3.*u;
    if(kind==5 && after>=0.) {kind=10;width+=.42*after;stretch=.32;axis=vec2(0,1);}
    float r=max(width*clockRate.w,center.w*1.6/resolution.y);
    center.xy+=r*(axis*uv.y*stretch+vec2(axis.y,-axis.x)*uv.x)*vec2(resolution.y/resolution.x,1.);
    float fade=(1.-smoothstep(.58,1.,u))*shape.z;
    if(kind==10)fade*=1.-smoothstep(0.,.36,after);
    if(kind==7)fade*=smoothstep(0.,.16,u);
    paint=vec4(mix(birth,death,u),fade);
    eyeDepth=center.w;
    gl_Position=center;
}

#ifdef GAZE_CLOUD_FIELD
layout(location=351) uniform vec4 cloudState; // enabled, cast, ground centre in kilometres
layout(binding=1,r16f) readonly uniform image2D cloudBeam;
layout(binding=2,rgba16f) readonly uniform image2D cloudDome;
layout(binding=3,rgba16f) readonly uniform image2D cloudyIrradiance;
vec3 cloudyFill(vec3 n) {
    vec2 uv=vec2((dot(n.xz,n.xz)>1.e-9?atan(n.x,-n.z)*.15915494:0.)+.5,n.y*.5+.5);
    vec2 pos=uv*vec2(32.,16.)-.5;
    ivec2 i=ivec2(floor(pos));
    int x=(i.x+32)%32,y=clamp(i.y,0,15),u=(x+1)%32,v=clamp(i.y+1,0,15);
    vec2 f=fract(pos);
    vec3 a=mix(imageLoad(cloudyIrradiance,ivec2(x,y)).rgb,imageLoad(cloudyIrradiance,ivec2(u,y)).rgb,f.x);
    vec3 b=mix(imageLoad(cloudyIrradiance,ivec2(x,v)).rgb,imageLoad(cloudyIrradiance,ivec2(u,v)).rgb,f.x);
    return mix(a,b,f.y);
}
float cloudSun(vec3 p,vec3 source) {
    if(cloudState.y==0. || source.y<.012)return 1.;
    vec2 ground=(p.xz-source.xz*p.y/source.y)*.001;
    vec2 uv=(ground-cloudState.zw)/5.12+.5;
    float edge=max(abs(uv.x-.5),abs(uv.y-.5));
    if(edge>=.5)return 1.;
    ivec2 size=imageSize(cloudBeam);
    vec2 at=clamp(uv*vec2(size)-.5,vec2(0),vec2(size)-1.001);
    ivec2 i=ivec2(at);
    vec2 f=fract(at);
    float a=mix(imageLoad(cloudBeam,i).x,imageLoad(cloudBeam,i+ivec2(1,0)).x,f.x);
    float b=mix(imageLoad(cloudBeam,i+ivec2(0,1)).x,imageLoad(cloudBeam,i+ivec2(1,1)).x,f.x);
    return mix(mix(a,b,f.y),1.,smoothstep(.44,.5,edge));
}
vec3 skyClouds(vec3 clear,vec3 d,float rough) {
    if(cloudState.x==0. || d.y<=0.)return clear;
    vec2 uv=vec2(atan(d.x,-d.z)*.15915494+.5,sqrt(d.y));
    ivec2 size=imageSize(cloudDome);
    ivec2 i=clamp(ivec2(uv*vec2(size)),ivec2(0),size-1);
    vec4 c=imageLoad(cloudDome,i);
    return mix(c.rgb+clear*c.a,clear,rough*rough);
}
#endif

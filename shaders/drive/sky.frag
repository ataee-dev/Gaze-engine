#version 450 core
layout(binding=2) uniform sampler2D hdr;
layout(location=0) uniform mat4 invVP;
layout(location=4) uniform vec3 eye;
layout(location=17) uniform vec4 solar;
layout(location=18) uniform vec4 weather;
in vec2 coord;
out vec4 color;
float hash(vec2 p){
    vec3 q=fract(p.xyx*.1031);q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
#include "air.glsl"
#include "clouds.glsl"
void main(){
    vec4 farPoint=invVP*vec4(coord*2.-1.,.98,1);
    vec3 d=normalize(farPoint.xyz/farPoint.w-eye),s=solar.xyz;
    float day=smoothstep(-.14,.11,s.y),noon=smoothstep(.04,.69,s.y);
    float storm=clamp(dot(weather.xyz,vec3(.93,.73,.61)),0.,1.);
    float alt=max(.001,d.y);
    float az=atan(d.x,-d.z)-atan(s.x,-s.z);
    vec2 uv=vec2(.609+az*.159155,.489-(asin(d.y)-min(.14,asin(s.y)))*.31831);
    vec3 cloudPhoto=textureLod(hdr,uv,0).rgb;
    float cosSun=max(0.,dot(d,s));
    vec3 dusk=vec3(1.,.44,.14);
    vec3 ray=skyScatter(d,s);
    vec3 sky=mix(clamp(cloudPhoto*vec3(.182,.141,.115),vec3(.01),vec3(2.6)),ray,noon);
    vec3 night=mix(vec3(.036,.054,.096),vec3(.001,.003,.014),pow(alt,.5));
    float stars=pow(hash(floor(d.xz/(alt+.3)*1120.)),460.)*smoothstep(.06,.31,alt);
    night+=stars*.64+vec3(.5,.71,1.)*(smoothstep(.99991,.99995,dot(d,-s))*2.+.05*pow(max(0.,dot(d,-s)),85.));
    sky=mix(night,sky,day);
    vec3 solarColor=airTransmittance(s.y+.015);
    sky+=solarColor*day*(1.-storm*.85)*(.5*pow(cosSun,15.)+3.*pow(cosSun,350.)+40.*smoothstep(.99992,.999966,cosSun));
    sky=mix(sky,mix(vec3(.013,.023,.04),vec3(.46,.51,.57),day),storm*(.35+.45*exp(-alt*7.)));
    color=vec4(cloudLayer(sky,eye,d,s,solar.w,storm,day),1.);
}

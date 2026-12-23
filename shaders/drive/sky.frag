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
float noise(vec2 p){
    vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float field(vec2 p){
    float a=0.,w=.54;
    for(int i=0;i<5;i++){a+=noise(p)*w;p=mat2(1.62,1.29,-1.29,1.62)*p;w*=.49;}
    return a;
}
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
    vec3 ray=mix(vec3(.64,.74,.91),vec3(.066,.238,.57),pow(alt,.42));
    vec3 sky=mix(clamp(cloudPhoto*vec3(.182,.141,.115),vec3(.01),vec3(2.6)),ray,noon);
    vec3 night=mix(vec3(.036,.054,.096),vec3(.001,.003,.014),pow(alt,.5));
    float stars=pow(hash(floor(d.xz/(alt+.3)*1120.)),460.)*smoothstep(.06,.31,alt);
    night+=stars*.64+vec3(.5,.71,1.)*(smoothstep(.99991,.99995,dot(d,-s))*2.+.05*pow(max(0.,dot(d,-s)),85.));
    sky=mix(night,sky,day);
    vec2 p=d.xz/(alt+.085)*1.12+eye.xz*.0005+solar.w*vec2(.0065,-.0017);
    float vapor=field(p);
    float cloud=smoothstep(.47-storm*.37,.78-storm*.36,vapor)*smoothstep(.01,.14,alt);
    float lit=clamp((vapor-field(p+s.xz*.19))*3.+.54,0.,1.);
    vec3 skyLight=mix(vec3(.015,.023,.042),mix(vec3(.94,.56,.33),vec3(1.6,1.64,1.72),noon),day);
    vec3 cloudLight=skyLight*(.32+.68*lit)*(1.-storm*.64);
    sky=mix(sky,cloudLight,cloud);
    vec3 solarColor=mix(dusk,vec3(1.,.92,.76),noon);
    sky+=solarColor*day*(1.-cloud*.91)*(1.-storm)*(.6*pow(cosSun,15.)+3.*pow(cosSun,350.)+40.*smoothstep(.99992,.999966,cosSun));
    sky=mix(sky,mix(vec3(.013,.023,.04),vec3(.37,.45,.52),day),storm*(.28+.57*exp(-alt*7.)));
    color=vec4(sky,1.);
}

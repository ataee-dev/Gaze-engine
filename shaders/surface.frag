#version 450 core
layout(binding=0) uniform sampler2D diffuse;
layout(binding=1) uniform sampler2D normalTex;
layout(binding=3) uniform sampler2DShadow shadows;
layout(binding=4) uniform sampler2D reflection;
layout(location=4) uniform mat4 lightVP;
layout(location=8) uniform vec3 eye;
layout(location=9) uniform int pass;
layout(location=10) uniform float time;
layout(location=11) uniform vec2 resolution;
layout(location=12) uniform int kind;
layout(location=13) uniform vec3 tint;
layout(location=14) uniform float roughness;
layout(location=15) uniform bool painted;
layout(location=16) uniform bool bump;
in vec3 P,N;
flat in vec4 paint;
in vec2 uv;
layout(location=0) out vec4 color;
layout(location=1) out vec4 geometry;
layout(binding=2) uniform sampler2D hdr;
layout(location=34) uniform vec3 sh[9];
layout(location=65) uniform int pointCount;
layout(location=66) uniform vec4 pointPos[16];
layout(location=82) uniform vec4 pointIntensity[16];
const vec3 sun=normalize(vec3(-.72,.39,-.56));
float hash(vec2 p){
    vec3 p3=fract(p.xyx*.1031);p3+=dot(p3,p3.yzx+33.33);
    return fract((p3.x+p3.y)*p3.z);
}
float noise(vec2 p){
    vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
#include "material.glsl"
#include "shadow.glsl"
vec3 mappedNormal(vec3 n){
    vec3 a=dFdx(P),b=dFdy(P);
    vec2 t=dFdx(uv),s=dFdy(uv);
    vec3 i=cross(b,n),j=cross(n,a);
    vec3 T=i*t.x+j*s.x, B=i*t.y+j*s.y;
    float k=inversesqrt(max(1.e-16,max(dot(T,T),dot(B,B))));
    vec3 map=texture(normalTex,uv).xyz*2.-1.;
    map.xy*=params.y;
    if(abs(tangent.w)>.5){
        T=normalize(tangent.xyz-n*dot(n,tangent.xyz));
        return normalize(mat3(T,cross(n,T)*sign(tangent.w),n)*map);
    }
    return normalize(mat3(T*k,B*k,n)*map);
}
#include "water.glsl"
vec3 lake(vec3 V,float dist){
    vec2 p=P.xz;
    float damp=.8+.42*noise(p*.41);
    vec2 wave=vec2(0);
    for(int i=0;i<5;i++){
        float f=1.5*pow(2.06,float(i));
        vec2 st=p*vec2(.55,1.52)*f+time*vec2(.22,-.28)*sqrt(f);
        wave+=vec2(noise(st),noise(st+42.))-.5;
        p=mat2(.92,.39,-.39,.92)*p;
    }
    wave*=damp;
    vec2 q=gl_FragCoord.xy/resolution;
    q+=wave*vec2(.0038,.014)*min(1.4,22./dist);
    vec3 r=texture(reflection,q).rgb;
    float fresnel=pow(1.-clamp(V.y+wave.y*.034,0.,1.),4.);
    vec3 base=vec3(.008,.047,.048)*(.84+.23*wave.x);
    base=lakeScatter(base,wave,dist);
    geometry=vec4(normalize(vec3(.12*wave.x,1.,.1*wave.y)),.17);
    return mix(base,r*vec3(.83,.94,1.),.27+.68*fresnel);
}
layout(location=2) out vec4 motion;
layout(location=3) out vec3 indirect;
in vec4 oldClip;
void main(){
    indirect=vec3(0.);
    motion=vec4(gl_FragCoord.xy/resolution-(oldClip.xy/max(.001,oldClip.w)*.5+.5),
                oldClip.w,float(oldClip.w>0.&&kind!=1));
    if(pass==1&&P.y<0.)discard;
    vec3 V=normalize(eye-P);
    float dist=length(eye-P);
    if(kind==1){color=vec4(lake(V,dist)*paint.rgb,1);return;}
    vec4 texel=painted?texture(diffuse,uv):vec4(1.);
    if(texel.a*vertexColor.a*opacity.x<opacity.y)discard;
    vec3 albedo=paint.rgb*vertexColor.rgb*tint*texel.rgb;
    vec2 factors=maps.x!=0?texture(mrTex,uv).gb:vec2(1);
    float metallic=params.x*factors.y;
    vec3 normal=normalize(N);
    vec3 n=bump?mappedNormal(normal):normal;
    float ao=materialAO(uv);
    if(kind==3){
        float snow=smoothstep(.34,.79,n.y)*smoothstep(54.,99.,P.y+noise(P.xz*.08)*22.);
        albedo=mix(albedo*.64,vec3(.95,.94,.98),snow);
    }
    if(kind==2){
        ao*=.45+.55*(1.-uv.y);
        albedo*=vec3(.48,.65,.56);
    }
    if(kind==5){
        float grass=smoothstep(.25,1.9,P.y+noise(P.xz*.6)*.68);
        albedo*=mix(vec3(.64,.62,.56),vec3(.32,.54,.2),grass);
    }
    if(P.y<.34)albedo*=.44+.56*smoothstep(-.02,.34,P.y);
    float vis=visibility(normal);
    float nl=max(dot(n,sun),0.);
    float rough=filteredRoughness(n,clamp(roughness*factors.x+paint.a,.06,1.));
    geometry=vec4(n,rough);
    vec3 r=reflect(-V,n);
    vec2 st=vec2(.638+atan(r.x,-r.z)*.159155,.532-asin(clamp(r.y,-1.,1.))*.31831);
    vec3 sky=textureLod(hdr,st,rough*float(textureQueryLevels(hdr)-1)).rgb*.16*vec3(1,.89,.8);
    vec3 irradiance=sh[0]+sh[1]*n.x+sh[2]*n.y+sh[3]*n.z+sh[4]*n.x*n.y+
        sh[5]*n.y*n.z+sh[6]*n.z*n.x+sh[7]*(n.x*n.x-n.z*n.z)+sh[8]*(3.*n.y*n.y-1.);
    vec3 direct=vec3(1.,.62,.31)*vis*nl*5.2;
    vec3 c=lighting(albedo,metallic,rough,n,V,sun,direct,max(irradiance,vec3(.02))*ao,
                    sky*ao*(1.-.55*rough))+glow(uv);
    for(int i=0;i<pointCount;i++){
        vec3 delta=pointPos[i].xyz-P;
        float d2=max(dot(delta,delta),.0001);
        vec3 L=delta*inversesqrt(d2);
        float attenuation=1./(d2+pointPos[i].w*pointPos[i].w);
        vec3 Li=pointIntensity[i].rgb*max(0.,dot(n,L))*attenuation;
        c+=lighting(albedo,metallic,rough,n,V,L,Li,vec3(0),vec3(0));
    }
    if(kind==4){
        float curtain=.77+.23*sin(uv.x*76.+sin(uv.y*5.));
        float shine=.55+.47*noise(P.xy*1.3)+.36*noise(P.zy*2.7);
        float edge=smoothstep(.0,.13,uv.x);
        c=vec3(3.6,1.13,.185)*curtain*shine*(.5+.5*edge);

    }
    if(kind!=4)indirect=albedo*(1.-metallic)*max(irradiance,vec3(.02))*ao*exp(-dist*.00205);
    float haze=1.-exp(-dist*.00205);
    float sunward=pow(max(0.,dot(-V,normalize(vec3(-.18,.18,-1.)))),12.);
    vec3 fog=mix(vec3(.21,.295,.395),vec3(.83,.45,.26),sunward*.65);
    c=mix(c,fog,haze);
    float mist=(1.-exp(-dist*.009))*exp(-max(0.,P.y)*.11);
    c=mix(c,fog,mist*.30);
    color=vec4(c,1);
}

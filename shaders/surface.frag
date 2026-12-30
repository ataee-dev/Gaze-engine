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
const vec3 sun=normalize(vec3(-.72,.39,-.56));
float hash(vec2 p){
    vec3 p3=fract(p.xyx*.1031);p3+=dot(p3,p3.yzx+33.33);
    return fract((p3.x+p3.y)*p3.z);
}
float noise(vec2 p){
    vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
#include "relief.glsl"
#include "views.glsl"
#include "tiles.glsl"
#include "coverage.glsl"
#include "ibl.glsl"
#include "energy.glsl"
#include "fabric.glsl"
#include "coat.glsl"
#include "microfacet.glsl"
#include "material.glsl"
#include "terrain.glsl"
#include "local_reflections.glsl"
#include "coat_sky.glsl"
#include "photometry.glsl"
#include "local_shadow.glsl"
#include "lighting.glsl"
#include "lightmap.glsl"
#include "probe_data.glsl"
#include "probes.glsl"
#include "shadow.glsl"
#include "contact.glsl"
vec3 mappedNormal(vec3 n){
    vec3 a=dFdx(P),b=dFdy(P);
    vec2 normalUV=mapUV(1,uv);
    vec4 frame=basisFor(1,tangent);
    vec2 t=dFdx(normalUV),s=dFdy(normalUV);
    vec3 i=cross(b,n),j=cross(n,a);
    vec3 T=i*t.x+j*s.x, B=i*t.y+j*s.y;
    float k=inversesqrt(max(1.e-16,max(dot(T,T),dot(B,B))));
    vec3 map=texture(normalTex,normalUV).xyz*2.-1.;
    map.xy*=params.y;
    if(abs(frame.w)>.5){
        T=normalize(frame.xyz-n*dot(n,frame.xyz));
        return normalize(mat3(T,cross(n,T)*sign(frame.w),n)*map);
    }
    return normalize(mat3(T*k,B*k,n)*map);
}
#include "water.glsl"
#include "transmission.glsl"
#include "wave_grid.glsl"
#include "water_interface.glsl"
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
#ifdef GAZE_WATER_OPTICS
    if(waterPlane.x!=0.) {
        vec3 normal=normalize(vec3(.115*wave.x*waterPlane.w,1.,.11*wave.y*waterPlane.w));
#ifdef GAZE_WAVE_FIELD
        if(gridWave.x>0.) {
            vec3 slopeNormal=waveCell(wavePosition,1).xyz;
            normal=normalize(slopeNormal+vec3(normal.x,0,normal.z)*.59);
        }
#endif
        geometry=vec4(normal,.09);
        vec3 foamLight=vec3(.79,.88,.94);
        vec3 light=interfaceLight(V,normal,dist,foamLight);
        if(waterDisplay==0 && waterPlane.x>0.)
            light+=vec3(1.,.84,.63)*pow(max(0.,dot(reflect(-V,normal),sun)),640.)*2.;
        return light;
    }
#endif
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
#ifdef GAZE_FOLIAGE
layout(location=372) uniform vec4 canopy;
#endif
#include "decals.glsl"
void main(){
    clearLobe();
#ifdef GAZE_FABRIC
    scattered=vec4(0.);
#endif
    indirect=vec3(0.);
    bounceReceiver=vec4(0.);
    motion=vec4(gl_FragCoord.xy/resolution-(oldClip.xy/max(.001,oldClip.w)*.5+.5),
                oldClip.w,oldClip.w<=0.?0.:kind==1?.18:1.);
#ifdef GAZE_WATER_OPTICS
    if(pass==1 && (waterPlane.x==0.?P.y:(P.y-waterPlane.y)*waterPlane.x)<0.)discard;
#else
    if(pass==1&&P.y<0.)discard;
#endif
    vec3 V=normalize(eye-P);
    float dist=length(eye-P);
    if(kind==1){color=vec4(lake(V,dist)*paint.rgb,1);return;}
    if(materialFlags.x==1 && reverseFace())discard;
    traceRelief(P,uv,normalize(N),V);
    vec4 texel=painted?baseSample(mapUV(0,uv)):vec4(1.);
    float coverage=texel.a*vertexColor.a*opacity.x;
#ifdef GAZE_TERRAIN
    if(groundMode.x!=0)coverage=1.;
#endif
    if(coverage<opacity.y)discard;
#ifdef GAZE_DEPTH_PEEL
    if(materialFlags.y==2 || materialFlags.y==3) {
        writeSurface(vec3(0.),coverage);
        return;
    }
#endif
    vec3 albedo=paint.rgb*vertexColor.rgb*tint*texel.rgb;
    if(materialFlags.z!=0){
        geometry=vec4(normalize(N),1.);
        writeSurface(albedo,coverage);
        return;
    }
    surfaceF0=dielectric.rgb*specularModulation(uv);
    vec2 factors=maps.x!=0?texture(mrTex,mapUV(2,uv)).gb:vec2(1);
    float metallic=params.x*factors.y;
    vec3 normal=normalize(N);
    if(materialFlags.x==2 && reverseFace())normal=-normal;
    vec3 n=bump?mappedNormal(normal):heightNormal(normal);
    float ao=materialAO(uv);
    if(kind==3){
        float snow=smoothstep(.34,.79,n.y)*smoothstep(54.,99.,P.y+noise(P.xz*.08)*22.);
        albedo=mix(albedo*.64,vec3(.95,.94,.98),snow);
    }
#ifdef GAZE_FOLIAGE
    if(kind==2 && canopy.x<=0.){
#else
    if(kind==2){
#endif
        ao*=.45+.55*(1.-uv.y);
        albedo*=vec3(.48,.65,.56);
    }
    if(kind==5){
        float grass=smoothstep(.25,1.9,P.y+noise(P.xz*.6)*.68);
        albedo*=mix(vec3(.64,.62,.56),vec3(.32,.54,.2),grass);
    }
    if(environmentScale.z>0.&&P.y<.34)albedo*=.44+.56*smoothstep(-.02,.34,P.y);
#ifdef GAZE_FOLIAGE
    float vis=visibility(canopy.x>0. && dot(normal,sun)<0.?-normal:normal);
#else
    float vis=visibility(normal);
#endif
#ifdef GAZE_CONTACT
    float contact=contactVisibility(normal);
    // These are estimates of the same visibility, so do not multiply them.
    vis=min(vis,contact);
    if(pass==0 && contactState.z>0.) {
        geometry=vec4(n,1.);
        writeSurface(vec3(contact),coverage);
        return;
    }
#endif
#ifdef GAZE_PCSS
    if(shadowMode.y!=0 && pass==0) {
        geometry=vec4(n,1.);
        writeSurface(cascadeColor(vis),coverage);
        return;
    }
#endif
    float rough=filteredRoughness(n,clamp(roughness*factors.x+paint.a,.06,1.));
#ifdef GAZE_TERRAIN
    if(groundMode.x!=0) {
        vec4 layers=groundSurface(normal,albedo,n,rough);
        if(groundMode.w!=0 && pass==0) {
            geometry=vec4(n,rough);
            vec3 weights=layers.xyz+layers.w*vec3(.58,.14,.56);
            writeSurface(groundMode.w==1?weights:n*.5+.5,1.);
            return;
        }
    }
#endif
#ifdef GAZE_DECALS
    float inkCoverage=surfaceMarks(P,normal,albedo,n,rough,metallic);
#endif
#ifdef GAZE_DECALS
    if(markState.z!=0 && pass==0) {
        geometry=vec4(n,rough);
        writeSurface(markState.z==1?vec3(inkCoverage):markState.z==2?n*.5+.5:vec3(rough,metallic,inkCoverage),coverage);
        return;
    }
#endif
    prepareCoat(normal,P,uv,tangent,vec2(params.w,dielectric.w),n,rough,metallic);
    prepareFabric(n,P,uv,tangent,metallic);
    float nl=max(dot(n,sun),0.);
    geometry=vec4(n,rough);
    vec3 r=environmentReflection(n,V,rough);
    vec2 st=vec2(.638+atan(r.x,-r.z)*.159155,.532-asin(clamp(r.y,-1.,1.))*.31831);
    vec3 sky=textureLod(hdr,st,rough*float(textureQueryLevels(hdr)-1)).rgb*.16*vec3(1,.89,.8);
    vec3 irradiance=sh[0]+sh[1]*n.x+sh[2]*n.y+sh[3]*n.z+sh[4]*n.x*n.y+
        sh[5]*n.y*n.z+sh[6]*n.z*n.x+sh[7]*(n.x*n.x-n.z*n.z)+sh[8]*(3.*n.y*n.y-1.);
    vec3 beam=vec3(1.,.62,.31);
#ifdef GAZE_WAVE_FIELD
    beam*=waterIrradiance(P);
#endif
    vec3 direct=beam*vis*nl*5.2*environmentScale.x;
    vec4 bounce=probeGI(P,n,reflect(-V,n));
    bounceReceiver=vec4(albedo*(1.-metallic)*(1.-surfaceF0),1.);
#ifdef GAZE_TRANSMISSION
    vec3 transmittedLight=volumeLight(n,V,albedo,rough,metallic);
    bounceReceiver.rgb*=1.-transmissionWeight;
    vec3 diffuseBase=albedo*(1.-metallic)*(1.-transmissionWeight);
#else
    vec3 diffuseBase=albedo*(1.-metallic);
#endif
    vec3 diffuseGI=bounce.rgb*bounceReceiver.rgb;
    vec3 diffuseEnv=max(irradiance,vec3(.02))*ao;
    vec3 specEnv=sky*ao*(1.-.55*rough);
    environmentLobes(n,r,rough,ao,clamp(dot(n,V),0.,1.),diffuseEnv,specEnv);
    vec3 c=lighting(albedo,metallic,rough,n,V,sun,direct,diffuseEnv*environmentScale.y,
                    localReflection(P,r,rough,ao,specEnv*environmentScale.y*bounce.w),beam*vis*5.2*environmentScale.x)+glow(uv);
#ifdef GAZE_SSR
    specularGain*=ao;
#endif
    c+=clearcoatEnvironment(V,ao,environmentScale.y*bounce.w)+diffuseGI;
#ifdef GAZE_TRANSMISSION
    c+=transmittedLight;
    c+=bakedConfig.x>0?readLightmap(albedo*(1.-transmissionWeight)):directLighting(P,albedo,metallic,rough,n,V);
#else
    c+=bakedConfig.x>0?readLightmap(albedo):directLighting(P,albedo,metallic,rough,n,V);
#endif
    if(kind==4){
        float curtain=.77+.23*sin(uv.x*76.+sin(uv.y*5.));
        float shine=.55+.47*noise(P.xy*1.3)+.36*noise(P.zy*2.7);
        float edge=smoothstep(.0,.13,uv.x);
        c=vec3(3.6,1.13,.185)*curtain*shine*(.5+.5*edge);

    }
    if(kind!=4)indirect=diffuseGI+diffuseBase*diffuseEnv*environmentScale.y*exp(-dist*.00205*environmentScale.z);
    float haze=1.-exp(-dist*.00205*environmentScale.z);
    float sunward=pow(max(0.,dot(-V,normalize(vec3(-.18,.18,-1.)))),12.);
    vec3 fog=mix(vec3(.21,.295,.395),vec3(.83,.45,.26),sunward*.65);
    c=mix(c,fog,haze);
    float mist=(1.-exp(-dist*.009))*exp(-max(0.,P.y)*.11);
    c=mix(c,fog,mist*.30*environmentScale.z);
#ifdef GAZE_SSR
    float air=(1.-haze)*(1.-mist*.30*environmentScale.z);
    if(separateAmbient) {
        indirect=kind==4?vec3(0):(ambientLobe+diffuseGI)*air;
        if(kind==4)fallbackSpecular=vec3(0);
    }
    fallbackSpecular*=air;
    specularGain*=air;
#endif
    writeSurface(occupancy(c),coverage);
}

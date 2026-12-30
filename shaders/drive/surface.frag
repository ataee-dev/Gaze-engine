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
layout(location=17) uniform vec4 solar;
layout(location=18) uniform vec4 weather;
layout(location=19) uniform vec4 car;
layout(location=20) uniform vec4 heading;
layout(location=21) uniform vec4 surfaceState;
layout(binding=2) uniform sampler2D hdr;
layout(binding=5) uniform sampler2D waves;
layout(binding=6) uniform sampler2D tracks;

layout(location=22) uniform int lightCount;
#ifdef GAZE_CITY
layout(location=65) uniform int flashCount;
layout(location=72) uniform bool procedural;
layout(location=66) uniform vec4 flashes[6];
#endif
layout(location=23) uniform vec3 lamps[6];
#include "air.glsl"
#include "planet_lookup.glsl"
#include "cloud_read.glsl"
float day,noon,storm,wet,snow;
vec3 sun,sunRGB;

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
#ifdef GAZE_HIGHWAY
    vec3 map=texture(normalTex,kind==6?normalUV*.235:normalUV).xyz*2.-1.;
#else
    vec3 map=texture(normalTex,normalUV).xyz*2.-1.;
#endif
    map.xy*=params.y;
    if(abs(frame.w)>.5){
        T=normalize(frame.xyz-n*dot(n,frame.xyz));
        return normalize(mat3(T,cross(n,T)*sign(frame.w),n)*map);
    }
    return normalize(mat3(T*k,B*k,n)*map);
}
float sat(float v){return clamp(v,0.,1.);}
vec3 skyLight(vec3 d,float rough){
#ifdef GAZE_PLANET
    if(planetState.x>0.) {
        vec3 result=atmosphereReflection(d,skySource(solar.xyz),rough);
#ifdef GAZE_CLOUD_FIELD
        result=skyClouds(result,d,rough);
#endif
        return result;
    }
#endif
    float angle=atan(d.x,-d.z)-atan(solar.x,-solar.z);
    vec3 sky=textureLod(hdr,vec2(.609+angle*.159155,.51-asin(clamp(d.y,-.999,.999))*.31831),rough*float(textureQueryLevels(hdr)-1)).rgb*.147;
    sky=mix(sky,mix(vec3(.64,.81,1.),vec3(.09,.24,.51),sqrt(sat(d.y))),noon);
    sky=mix(sky,vec3(.26,.34,.43),storm*.89);
    float rim=smoothstep(-.16,.11,d.y);
    return mix(vec3(.021,.029,.046),sky,day)*(.16+.84*rim)+sunRGB*pow(sat(dot(d,sun)),215.)*1.7;
}
vec2 slope(vec2 p){
    float e=1./128.;
    return vec2(texture(waves,p+vec2(e,0)).r-texture(waves,p-vec2(e,0)).r,
        texture(waves,p+vec2(0,e)).r-texture(waves,p-vec2(0,e)).r);
}
#include "water.glsl"
#define GAZE_DRIVE_VOLUME
#include "transmission.glsl"
#include "wave_grid.glsl"
#include "water_interface.glsl"
#define GAZE_PRECIPITATION_SURFACE
#include "deposition.glsl"
#include "wet_road.glsl"
vec3 lake(vec3 V,float dist){
    vec2 p=P.xz;
    vec2 wave=vec2(0);
    for(int i=0;i<5;i++){
        float f=.75*pow(2.18,float(i));
        vec2 st=p*vec2(.64,1.52)*f+time*vec2(.22,-.28)*sqrt(f);
        wave+=(vec2(noise(st),noise(st+42.))-.5)*(.87-.07*float(i));
        p=mat2(.92,.39,-.39,.92)*p;
    }
    wave*=.8+weather.x*1.22;
    wave+=slope(P.xz/8.)*2.;
    wave+=N.xz*4.75;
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
        vec3 foamLight=vec3(.79,.88,.94)*(.05+.95*day);
        vec3 light=interfaceLight(V,normal,dist,foamLight);
        if(waterDisplay==0 && waterPlane.x>0.)
            light+=sunRGB*pow(max(0.,dot(reflect(-V,normal),sun)),640.)*2.;
        return light;
    }
#endif
    vec2 q=gl_FragCoord.xy/resolution+wave*vec2(.009,.028)*min(1.35,32./dist);
    vec3 r=texture(reflection,q).rgb;
    float fresnel=pow(1.-sat(V.y+wave.y*.045),4.);
    vec3 base=vec3(.008,.113,.132)*(.85+.28*wave.x)*(.07+.93*day);
#ifdef GAZE_PLANET
    if(planetState.x>0.) {
        vec3 incident=diffuseSky(vec3(0,1,0),skySource(solar.xyz))+sunRGB*max(0.,sun.y);
#ifdef GAZE_CLOUD_FIELD
        if(cloudState.x>0.)incident=cloudyFill(vec3(0,1,0))+sunRGB*max(0.,sun.y);
#endif
        base=vec3(.008,.113,.132)*(.85+.28*wave.x)*incident*.34;
    }
#endif
    vec3 n=normalize(vec3(wave.x*.16,1,wave.y*.13));
    vec3 sparkle=sunRGB*pow(sat(dot(reflect(-V,n),sun)),580.)*2.7;
    base=lakeScatter(base,wave,dist);
    geometry=vec4(normalize(vec3(.12*wave.x,1.,.1*wave.y)),.17);
    return mix(base,r*vec3(.78,.93,1.),.26+.7*fresnel)+sparkle;
}
vec3 headlights(vec3 offset,float along,vec3 right){
    vec3 sum=vec3(0);
    for(int j=-1;j<2;j+=2){
        vec3 q=offset-heading.xyz*2.2-vec3(0,.61,0)-right*float(j)*.67;
        float range=length(q);
        vec3 vector=normalize(heading.xyz+vec3(0,-.08,0)+right*float(j)*.053);
        float beam=smoothstep(.854,.989,dot(normalize(q),vector));
        sum+=vec3(.87,.91,1.)*beam*24./(1.+range*range*.067)*smoothstep(1.9,2.52,along);
    }
    return sum;
}
vec3 haze(vec3 c,vec3 V,float dist){
#ifdef GAZE_PLANET
    if(planetState.x>0.) {
        vec3 tr;
        vec3 inscatter=aerial(dist,-V,skySource(solar.xyz),tr);
#ifdef GAZE_SSR
        fallbackSpecular*=tr;
        specularGain*=tr;
#endif
        c=c*tr+inscatter;
        if(dot(weather.xyz,vec3(1))<=0.)return c;
    }
#endif
    float density=.0015+.0045*weather.x+.006*weather.y+.023*weather.z;
    float falloff=.32+.68*exp(-max(0.,P.y-7.)*.013);
    float forward=pow(sat(dot(-V,sun)),12.);
    vec3 color=mix(vec3(.022,.038,.074),mix(vec3(.40,.49,.59),vec3(.40,.52,.71),noon),day);
    color=mix(color,vec3(.95,.50,.23),forward*(1.-storm)*day*(1.-noon*.9));
    float low=exp(-max(P.y,0.)*.095)*sat(1.-exp(-dist*.013));
    float transmission=exp(-density*dist*falloff-low*(.29+storm*.6));
#ifdef GAZE_CITY
    if(procedural)transmission=exp(-density*dist*falloff);
#endif
#ifdef GAZE_SSR
    fallbackSpecular*=transmission;
    specularGain*=transmission;
#endif
#ifdef GAZE_CITY
    if(procedural)return mix(color,c,transmission);
#endif
    if(pass==0&&dist>7.&&day>.06&&kind!=1){
        // Integrate light visibility through the first metres of haze.
        float a=hash(gl_FragCoord.xy);
        float travel=min(dist,54.);
        float scatter=0.;
        for(int i=0;i<8;i++){
            vec3 q=(lightVP*vec4(eye-V*((float(i)+a)/8.*travel),1.)).xyz*.5+.5;
            if(all(lessThan(abs(q.xy-.5),vec2(.5))))scatter+=texture(shadows,q);
        }
#ifdef GAZE_HIGHWAY
        c+=sunRGB*(.04+.28*forward)*scatter*.125*(1.-exp(-density*travel));
#else
        c+=sunRGB*(.075+.6*forward)*scatter*.125*(1.-exp(-density*travel));
#endif
    }
    return mix(color,c,transmission);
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
#ifdef GAZE_CITY
    if(procedural && paint.a < -9.){
        geometry=vec4(0.,0.,1.,1.);
        color=vec4(paint.rgb*1.65,1.);
        return;
    }
#endif
#ifdef GAZE_WATER_OPTICS
    if(pass==1 && (waterPlane.x==0.?P.y:(P.y-waterPlane.y)*waterPlane.x)<0.)discard;
#else
    if(pass==1&&P.y<0.)discard;
#endif
    if(pass==3&&dot(P-car.xyz,vec3(0,1,0)-heading.xyz*heading.y)<-.065)discard;
    vec3 V=normalize(eye-P);
    float dist=length(eye-P);
    day=smoothstep(-.14,.11,solar.y);noon=smoothstep(.08,.72,solar.y);
    storm=sat(weather.x*.94+weather.y*.82+weather.z*.65);
    wet=weather.w;snow=surfaceState.x;
    sun=normalize(vec3(solar.x,max(.09,solar.y),solar.z));
    if(solar.y<-.05)sun=-solar.xyz;
    sunRGB=mix(vec3(.046,.075,.147),2.54*airTransmittance(solar.y+.024),day)*(1.-storm*.85);
#ifdef GAZE_CITY
    if(procedural)sunRGB*=vec3(.67,.62,.56);
#endif
#ifdef GAZE_PLANET
    if(planetState.x>0.) {
        vec3 source=skySource(solar.xyz);
        sun=normalize(vec3(source.x,max(.004,source.y),source.z));
        sunRGB=planetState.z*beamTr(planetState.y,source.y)*.318309886*(1.-storm*.85);
#ifdef GAZE_CLOUD_FIELD
        sunRGB*=cloudSun(P,source);
#endif
    }
#endif
    if(kind==1) {
        vec3 L=lake(V,dist)*paint.rgb;
#ifdef GAZE_WATER_OPTICS
        if(waterPlane.x<0. || (waterPlane.x!=0. && waterDisplay!=0)) {color=vec4(L,1);return;}
#endif
        color=vec4(haze(L,V,dist),1);return;
    }
    vec2 tc=uv;
    if(kind==6)tc*=.235;
    if(materialFlags.x==1 && reverseFace())discard;
    traceRelief(P,uv,normalize(N),V);
    vec4 texel=painted?baseSample(mapUV(0,tc)):vec4(1.);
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
#ifdef GAZE_CITY
    if(procedural && P.y<.03 && P.y>-.005){
        float aggregate=hash(floor(P.xz*85.))-.5;
        albedo*=.97+aggregate*.23+noise(P.xz*.87)*.085;
    }
#endif
    if(kind==15 && paint.a<-.04)albedo=vec3(.62,.46,.32)*paint.rgb;
#ifdef GAZE_HIGHWAY
    vec2 factors=maps.x!=0?texture(mrTex,mapUV(2,tc)).gb:vec2(1);
#else
    vec2 factors=maps.x!=0?texture(mrTex,mapUV(2,uv)).gb:vec2(1);
#endif
    float metallic=params.x*factors.y;
    vec3 normal=normalize(N);
    if(dot(normal,V)<0.)normal=-normal;
    vec3 n=bump?mappedNormal(normal):heightNormal(normal);
#ifdef GAZE_FOLIAGE
    if(kind==2 && canopy.x<=0.){
#else
    if(kind==2){
#endif
        n=normalize(vec3(.3*(uv.x-.5),.64,.18));albedo*=.77*vec3(.55,.62,.48)*(.65+.49*(1.-uv.y));}
    if(kind==7)albedo*=.74;
    if(kind==10)albedo*=.39;
#ifdef GAZE_HIGHWAY
    if(kind==15)albedo*=vec3(.92,.44,.28);
    float ao=materialAO(tc),damp=0.,powder=0.;
#else
    if(kind==15)albedo*=vec3(.76,.55,.42);
    float ao=materialAO(uv),damp=0.,powder=0.;
#endif
    float rough=clamp(roughness*factors.x+paint.a,.06,1.);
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
    float substrate=rough;
#endif
#ifdef GAZE_PRECIPITATION
    if(weatherGrid.w>0.) {
        vec2 mass=weatherOn(P,normal.y,vec2(wet,snow));
        wet=mass.x;snow=mass.y;
        if(kind!=6 && kind!=1) {
            albedo*=exp(-vec3(.46,.43,.39)*wet*(1.-metallic));
            rough=mix(rough,min(.21,rough),wet*.76);
        }
    }
#endif
    float pool=0.;
    vec3 delta=P-car.xyz;
    vec3 right=normalize(cross(heading.xyz,vec3(0,1,0)));
    float longitudinal=dot(delta,heading.xyz),side=dot(delta,right);
    bool autoPaint=kind==15;
    bool metal=metallic>.01;
    if(kind==6){
        float x=abs(uv.x);
#ifdef GAZE_HIGHWAY
        float lane=1.-smoothstep(.33,.86,abs(min(abs(x-2.45),abs(x-6.25))-.85));
        mat2 turn=mat2(.8,.6,-.6,.8);
        float patchy=noise(turn*P.xz*.58)*.44+.32*noise(P.xz*2.65)+.24*noise(turn*P.xz*5.8);
#else
        float lane=1.-smoothstep(.59,1.13,abs(abs(x-2.27)-.85));
        float patchy=noise(P.xz*.78)*.55+.45*noise(P.xz*2.65);
#endif
        float aa=clamp(fwidth(uv.x),.008,.08);
#ifdef GAZE_HIGHWAY
        float white=1.-smoothstep(.065-aa,.065+aa,abs(x-8.19));
        float yellow=1.-smoothstep(.052-aa,.052+aa,abs(x-.62));
        float dash=1.-smoothstep(1.72,1.84,abs(mod(uv.y,10.)-5.));
        white=max(white,dash*(1.-smoothstep(.078-aa,.078+aa,abs(x-4.35))));
#else
        float white=1.-smoothstep(.065-aa,.065+aa,abs(x-4.61));
        float yellow=1.-smoothstep(.052-aa,.052+aa,abs(x-.112));
#endif
        albedo*=mix(1.05,.72,lane);
        albedo=mix(albedo,vec3(.81,.8,.67),white*smoothstep(.06,.32,patchy));
        albedo=mix(albedo,vec3(.94,.49,.048),yellow*smoothstep(.1,.32,patchy));
#ifdef GAZE_HIGHWAY
        damp=wet*(.21+.53*smoothstep(.24,.74,patchy-.14*lane));
        rough=mix(.74,.17,damp);
        n=normalize(mix(normal,n,.31-damp*.26));
#else
        damp=wet*smoothstep(.30,.64,patchy-.13*lane);
        rough=mix(.76,.116,damp);
        n=normalize(mix(normal,n,.45-damp*.37));
#endif
#ifdef GAZE_DECALS
        if(inkCoverage>0.)rough=mix(rough,substrate,inkCoverage*(1.-damp));
#endif
        if(wet>.01)n=normalize(n+vec3(slope(P.xz/8.)*.047,0).xzy*damp);
        vec2 path=texture(tracks,vec2(fract(uv.y/surfaceState.w),.5)).rg;
        float tire=(1.-smoothstep(.12,.225,abs(abs(uv.x-path.x)-.86)))*path.y;
        powder=snow*smoothstep(-.23,.54,patchy+snow*.36-lane*.52)*(1.-tire*.97);
        if(wetRoad.x) {
            pool=filmCoverage(P,lane,tire,patchy,normal)*(1.-powder);
            damp=clamp(wet,0.,1.)*(1.-powder);
            rough=mix(mix(.78,.44,damp),.075,pool);
#ifdef GAZE_DECALS
            if(inkCoverage>0.)rough=mix(rough,substrate,inkCoverage*(1.-pool)*(1.-damp*.65));
#endif
            surfaceF0=mix(surfaceF0,vec3(.02037),mix(damp*.45,1.,pool));
            metallic*=1.-pool;
            vec3 waterNormal=normalize(normal+vec3(slope(P.xz/8.)*.047,0.).xzy);
            n=normalize(mix(n,waterNormal,pool));
            float granular=1.-smoothstep(.012,.061,length(fwidth(P.xz)));
            float grit=noise(P.xz*107.)-.5;
            albedo*=1.+.69*grit*granular*(1.-pool);
            rough=clamp(rough+.12*grit*granular*(1.-pool),.06,1.);
            // Effective double-pass absorption in the porous substrate.
            albedo*=exp(-vec3(.69,.66,.63)*damp);
        } else albedo*=1.-wet*.44;
#ifdef GAZE_PRECIPITATION
        if(weatherGrid.w>0. && drops.z>0. && drops.x>0. && wet>.01 && dist<18.) {
            vec2 ripple=rainWave(P.xz)*max(pool,.23*damp)*(1.-smoothstep(10.,18.,dist));
            n=normalize(n+vec3(ripple.x,0.,ripple.y));
        }
#endif
        ao*=.27+.73*smoothstep(.59,1.38,length(vec2(side, longitudinal*.44)));
#ifdef GAZE_HIGHWAY
        ao*=.58+.42*smoothstep(0.,.57,abs(x-8.84));
#else
        ao*=.58+.42*smoothstep(0.,.57,abs(x-5.3));
#endif
    }else if(kind==3){
        powder=smoothstep(.33,.79,n.y)*smoothstep(65.,148.,P.y+noise(P.xz*.08)*41.);
        albedo*=.78;
    }else if(kind==8||kind==9||kind==20){
        albedo*=vec3(.59,.62,.56)*(1.-wet*.43);
        if(P.y<.51)albedo*=.4;
    }
    if(kind!=6&&kind!=1&&kind!=16&&kind!=17&&kind!=13){
        float factor=kind==2?.48:kind==7?.28:metal?.26:1.;
        powder=max(powder,snow*smoothstep(.09,.72,n.y+noise(P.xz*4.3)*.51-.22)*factor);
    }
    albedo=mix(albedo,vec3(.79,.85,.91)*(.84+.19*noise(P.xz*11.)),powder);
    rough=mix(rough,.82,powder);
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
#ifdef GAZE_DECALS
    if(markState.z!=0 && pass==0) {
        geometry=vec4(n,rough);
        writeSurface(markState.z==1?vec3(inkCoverage):markState.z==2?n*.5+.5:vec3(rough,metallic,inkCoverage),coverage);
        return;
    }
#endif
    float nv=clamp(dot(n,V),0.,1.);
    metallic*=1.-powder;
    rough=filteredRoughness(n,rough);
    prepareCoat(normal,P,uv,tangent,vec2(params.w,dielectric.w),n,rough,metallic);
    prepareFabric(n,P,uv,tangent,metallic);
    float nl=max(dot(n,sun),0.);
    geometry=vec4(n,rough);
#ifdef GAZE_WAVE_FIELD
    sunRGB*=waterIrradiance(P);
#endif
    vec3 direct=sunRGB*vis*nl*pi;
    vec3 sky=mix(vec3(.041,.071,.135),mix(vec3(.33,.42,.59),vec3(.48,.58,.69),storm),day);
    vec3 ambient=mix(sky*vec3(.44,.33,.23),sky,n.y*.5+.5)*ao;
    vec3 reflected=environmentReflection(n,V,rough);
    vec3 env=skyLight(reflected,rough);
#ifdef GAZE_HIGHWAY
    // Ground bounce and the broad, cool sky fill retain detail under the fenders.
    if(autoPaint || kind==14 || kind==18 || kind==19){
        float bounce=1.-smoothstep(-.7,.58,n.y);
        vec3 fill=vec3(.17,.20,.27)+bounce*vec3(.14,.075,.035);
        ambient+=day*fill;
        env+=day*mix(fill*.68,vec3(.19,.24,.31),smoothstep(.0,.45,reflected.y))*(autoPaint?.25:1.);
    }
#endif
#ifdef GAZE_PLANET
    if(planetState.x>0.)ambient=diffuseSky(n,skySource(solar.xyz))*ao;
#ifdef GAZE_CLOUD_FIELD
    if(cloudState.x>0.)ambient=cloudyFill(n)*ao;
#endif
#endif
    vec3 specEnv=env*ao*(1.-.6*rough);
    environmentLobes(n,reflected,rough,ao,nv,ambient,specEnv);
    direct*=environmentScale.x; ambient*=environmentScale.y; env*=environmentScale.y;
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
    vec3 probe=localReflection(P,reflected,rough,ao,specEnv*environmentScale.y*bounce.w);
    float mirrorWeight=0.;
    vec3 incoming=probe;
    if(wetRoad.x && kind==6)incoming=roadRadiance(probe,n,normal,pool,rough,ao,dist,mirrorWeight);
    vec3 c=lighting(albedo,metallic,rough,n,V,sun,direct,ambient,incoming,sunRGB*vis*pi*environmentScale.x)+glow(uv);
#ifdef GAZE_SSR
    specularGain*=ao;
    // The screen hit can replace only the unclaimed portion of the probe.
    // Total weights are mirror, (1-mirror)*confidence and the remainder.
    if(mirrorWeight>0.) {
        specularGain*=1.-mirrorWeight;
        fallbackSpecular=probe*specularGain/max(.00001,ao);
    }
#endif
    c+=clearcoatEnvironment(V,ao,environmentScale.y*bounce.w)+diffuseGI;
#ifdef GAZE_TRANSMISSION
    c+=transmittedLight;
    c+=bakedConfig.x>0?readLightmap(albedo*(1.-transmissionWeight)):directLighting(P,albedo,metallic,rough,n,V);
#else
    c+=bakedConfig.x>0?readLightmap(albedo):directLighting(P,albedo,metallic,rough,n,V);
#endif
#ifdef GAZE_SSR
    if(separateAmbient) {
        indirect=ambientLobe+diffuseGI;
        if(environmentScale.z>0.)indirect*=exp(-dist*(.0015+.0045*weather.x+.006*weather.y+.023*weather.z));
    } else
#endif
    indirect=diffuseGI+diffuseBase*ambient*exp(-dist*(.0015+.0045*weather.x+.006*weather.y+.023*weather.z));
#ifdef GAZE_PLANET
    if(planetState.x>0.) {
        vec3 tr;
        aerial(dist,-V,skySource(solar.xyz),tr);
        indirect=(diffuseGI+diffuseBase*ambient)*tr;
#ifdef GAZE_SSR
        if(separateAmbient)indirect=(diffuseGI+ambientLobe)*tr;
#endif
    }
#endif
#ifdef GAZE_COAT
#ifdef GAZE_TRANSMISSION
    if(transmissionWeight<=0.)
#endif
    if(!wetRoad.x && ((autoPaint && !layered)||kind==14||kind==6)){
#else
#ifdef GAZE_TRANSMISSION
    if(transmissionWeight<=0.)
#endif
    if(!wetRoad.x && (autoPaint||kind==14||kind==6)){
#endif
        if(kind==6&&wet>.01&&pass==0){
            vec2 q=gl_FragCoord.xy/resolution+(n.xz-normal.xz)*vec2(.066,.24);
            vec2 streak=vec2(.0009,.006)*(1.3-damp*.6);
            vec3 road=texture(opaqueColor,q).rgb*.4;
            for(int j=1;j<=3;j++)road+=.1*(texture(opaqueColor,q+streak*j).rgb+texture(opaqueColor,q-streak*j).rgb);
            env=mix(road,env,smoothstep(18.,58.,dist));
        }
        if(autoPaint||kind==14){
            // Approximate the horizon of the forest in the clear coat.
            float rad=atan(reflected.z,reflected.x);
            float ridge=.16+.18*noise(vec2(rad*8.,2.))+.16*noise(vec2(rad*47.,5.));
            float canopy=smoothstep(ridge-.067,ridge+.015,reflected.y);
            env=mix(vec3(.021,.036,.042)*(.1+day),env,canopy);
            if(autoPaint){
#ifdef GAZE_HIGHWAY
                c*=.55+.45*smoothstep(-.4,.51,n.y);
                c+=albedo*(.05+.14*canopy)*day;
#else
                c*=.39+.61*smoothstep(-.4,.51,n.y);
                c+=albedo*(.035+.14*canopy)*day;
#endif
            }
        }
#ifdef GAZE_HIGHWAY
        float factor=kind==6?wet*.073+.46*damp:kind==14?.64:.32;
#else
        float factor=kind==6?wet*.12+.83*damp:kind==14?.64:.32;
#endif
        float fres=.14+.86*pow(1.-sat(nv),2.6);
#ifdef GAZE_HIGHWAY
        c+=min(env,vec3(kind==6?2.45:5.))*factor*fres*(1.-powder)*ao;
#else
        c+=env*factor*fres*(1.-powder)*ao;
#endif
        if(autoPaint)c+=vec3(1.,.23,.035)*pow(1.-sat(nv),2.)*day*.114;
    }
#ifdef GAZE_CITY
    for(int i=0;i<flashCount;++i){
        vec3 toLight=flashes[i].xyz-P;
        float range2=dot(toLight,toLight);
        float attenuation=(1.-smoothstep(20.,100.,range2))/(1.+range2);
        c+=vec3(1.,.34,.075)*flashes[i].w*attenuation*albedo*(.14+.86*sat(dot(n,normalize(toLight))));
    }
#endif
    float night=1.-day;
    if(kind==6||kind==8||kind==9||kind==20||kind==10||kind==2||kind==7){
        c+=albedo*headlights(delta,longitudinal,right)*(.064+.936*night+storm*.27);
        if(kind==6 && !wetRoad.x){
            float shine=pow(max(0.,dot(normalize(vec3(.1,1.,.1)),n)),2.);
            float cones=exp(-pow(abs(abs(side)-.62)/.41,2.))*exp(-abs(longitudinal+2.25)*.37);
            float back=-longitudinal-2.2;
            float track=abs(abs(side)-.71)/(.105+.037*max(back,0.));
            float streak=exp(-track*track)*smoothstep(-.35,.18,back)*exp(-max(0.,back)*.52);
            c+=vec3(1.,.012,.003)*(cones*.22+streak*(.78+1.6*heading.w))*(wet+.05)*shine*(.5+.7*damp);

        }
    }
    if(night>.01){
        for(int i=0;i<lightCount;i++){
            vec3 from=lamps[i]-P;
            float range2=dot(from,from);
            if(range2>490.)continue;
            vec3 L=normalize(from);
            float beam=smoothstep(.35,.91,L.y)*night*(1.-smoothstep(220.,490.,range2));
            vec3 lum=vec3(1.,.51,.19)*beam*136./(1.+range2);
            c+=lum*albedo*sat(dot(n,L));
            c+=lum*pow(sat(dot(reflect(-V,n),L)),mix(7.,186.,1.-rough))*(.04+damp*.84);
        }
    }
#ifdef GAZE_HIGHWAY
    if(kind==16)c+=vec3(.88,.012,.003)*(.7+.5*nv+heading.w*3.);
#else
    if(kind==16)c=vec3(4.5,.025,.013)*(1.+heading.w*2.);
#endif
    if(kind==17)c=vec3(1.,.89,.71)*(day*.95+night*6.);
    if(kind==13)c=vec3(1.8,.47,.036)*(.45+.55*night);
#ifdef GAZE_HIGHWAY
    if(kind==6 && !wetRoad.x){
        float occlusion=1.-smoothstep(.65,1.38,length(vec2(side*.88,longitudinal*.41)));
        float grain=texture(diffuse,tc*2.7).g;
        c*=clamp(.65+grain*1.6,.68,1.3);
        c*=1.-.70*occlusion;
        c*=.53+.47*smoothstep(.13,1.24,abs(uv.x));
    }
    if(kind==14)coverage=mix(coverage,1.,pow(1.-nv,3.));
#endif
    if(wetRoad.z && pass==0 && kind==6)c=vec3(pool,mirrorWeight,rough);
    writeSurface(occupancy(environmentScale.z>0. && !wetRoad.z?haze(c,V,dist):c),coverage);
}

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
layout(location=23) uniform vec3 lamps[6];
#include "air.glsl"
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
float sat(float v){return clamp(v,0.,1.);}
vec3 skyLight(vec3 d,float rough){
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
    vec2 q=gl_FragCoord.xy/resolution+wave*vec2(.009,.028)*min(1.35,32./dist);
    vec3 r=texture(reflection,q).rgb;
    float fresnel=pow(1.-sat(V.y+wave.y*.045),4.);
    vec3 base=vec3(.008,.113,.132)*(.85+.28*wave.x)*(.07+.93*day);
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
    float density=.0015+.0045*weather.x+.006*weather.y+.023*weather.z;
    float falloff=.32+.68*exp(-max(0.,P.y-7.)*.013);
    float forward=pow(sat(dot(-V,sun)),12.);
    vec3 color=mix(vec3(.022,.038,.074),mix(vec3(.40,.49,.59),vec3(.40,.52,.71),noon),day);
    color=mix(color,vec3(.95,.50,.23),forward*(1.-storm)*day*(1.-noon*.9));
    float low=exp(-max(P.y,0.)*.095)*sat(1.-exp(-dist*.013));
    float transmission=exp(-density*dist*falloff-low*(.29+storm*.6));
    if(pass==0&&dist>7.&&day>.06&&kind!=1){
        // Integrate light visibility through the first metres of haze.
        float a=hash(gl_FragCoord.xy);
        float travel=min(dist,54.);
        float scatter=0.;
        for(int i=0;i<8;i++){
            vec3 q=(lightVP*vec4(eye-V*((float(i)+a)/8.*travel),1.)).xyz*.5+.5;
            if(all(lessThan(abs(q.xy-.5),vec2(.5))))scatter+=texture(shadows,q);
        }
        c+=sunRGB*(.075+.6*forward)*scatter*.125*(1.-exp(-density*travel));
    }
    return mix(color,c,transmission);
}
layout(location=2) out vec4 motion;
layout(location=3) out vec3 indirect;
in vec4 oldClip;
void main(){
    indirect=vec3(0.);
    motion=vec4(gl_FragCoord.xy/resolution-(oldClip.xy/max(.001,oldClip.w)*.5+.5),
                oldClip.w,float(oldClip.w>0.&&kind!=1));
    if(pass==1&&P.y<0.)discard;
    if(pass==3&&dot(P-car.xyz,vec3(0,1,0)-heading.xyz*heading.y)<-.065)discard;
    vec3 V=normalize(eye-P);
    float dist=length(eye-P);
    day=smoothstep(-.14,.11,solar.y);noon=smoothstep(.08,.72,solar.y);
    storm=sat(weather.x*.94+weather.y*.82+weather.z*.65);
    wet=weather.w;snow=surfaceState.x;
    sun=normalize(vec3(solar.x,max(.09,solar.y),solar.z));
    if(solar.y<-.05)sun=-solar.xyz;
    sunRGB=mix(vec3(.046,.075,.147),2.54*airTransmittance(solar.y+.024),day)*(1.-storm*.85);
    if(kind==1){color=vec4(haze(lake(V,dist)*paint.rgb,V,dist),1);return;}
    vec2 tc=uv;
    if(kind==6)tc*=.235;
    vec4 texel=painted?texture(diffuse,tc):vec4(1.);
    if(texel.a*vertexColor.a*opacity.x<opacity.y)discard;
    vec3 albedo=paint.rgb*vertexColor.rgb*tint*texel.rgb;
    if(kind==15 && paint.a<-.04)albedo=vec3(.62,.46,.32)*paint.rgb;
    vec2 factors=maps.x!=0?texture(mrTex,uv).gb:vec2(1);
    float metallic=params.x*factors.y;
    vec3 normal=normalize(N);
    if(dot(normal,V)<0.)normal=-normal;
    vec3 n=bump?mappedNormal(normal):normal;
    if(kind==2){n=normalize(vec3(.3*(uv.x-.5),.64,.18));albedo*=.77*vec3(.55,.62,.48)*(.65+.49*(1.-uv.y));}
    if(kind==7)albedo*=.74;
    if(kind==10)albedo*=.39;
    if(kind==15)albedo*=vec3(.76,.55,.42);
    float ao=materialAO(uv),damp=0.,powder=0.;
    float rough=clamp(roughness*factors.x+paint.a,.06,1.);
    vec3 delta=P-car.xyz;
    vec3 right=normalize(cross(heading.xyz,vec3(0,1,0)));
    float longitudinal=dot(delta,heading.xyz),side=dot(delta,right);
    bool autoPaint=kind==15;
    bool metal=metallic>.01;
    if(kind==6){
        float x=abs(uv.x);
        float lane=1.-smoothstep(.59,1.13,abs(abs(x-2.27)-.85));
        float patchy=noise(P.xz*.78)*.55+.45*noise(P.xz*2.65);
        float aa=clamp(fwidth(uv.x),.008,.08);
        float white=1.-smoothstep(.065-aa,.065+aa,abs(x-4.61));
        float yellow=1.-smoothstep(.052-aa,.052+aa,abs(x-.112));
        albedo*=mix(1.05,.72,lane);
        albedo=mix(albedo,vec3(.81,.8,.67),white*smoothstep(.06,.32,patchy));
        albedo=mix(albedo,vec3(.94,.49,.048),yellow*smoothstep(.1,.32,patchy));
        damp=wet*smoothstep(.30,.64,patchy-.13*lane);
        rough=mix(.76,.116,damp);
        n=normalize(mix(normal,n,.45-damp*.37));
        if(wet>.01)n=normalize(n+vec3(slope(P.xz/8.)*.047,0).xzy*damp);
        vec2 path=texture(tracks,vec2(fract(uv.y/surfaceState.w),.5)).rg;
        float tire=(1.-smoothstep(.12,.225,abs(abs(uv.x-path.x)-.86)))*path.y;
        powder=snow*smoothstep(-.23,.54,patchy+snow*.36-lane*.52)*(1.-tire*.97);
        albedo*=1.-wet*.44;
        ao*=.27+.73*smoothstep(.59,1.38,length(vec2(side, longitudinal*.44)));
        ao*=.58+.42*smoothstep(0.,.57,abs(x-5.3));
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
    float vis=visibility(normal);
    float nl=max(dot(n,sun),0.);
    float nv=clamp(dot(n,V),0.,1.);
    metallic*=1.-powder;
    rough=filteredRoughness(n,rough);
    geometry=vec4(n,rough);
    vec3 direct=sunRGB*vis*nl*pi;
    vec3 sky=mix(vec3(.041,.071,.135),mix(vec3(.33,.42,.59),vec3(.48,.58,.69),storm),day);
    vec3 ambient=mix(sky*vec3(.44,.33,.23),sky,n.y*.5+.5)*ao;
    vec3 reflected=reflect(-V,n);
    vec3 env=skyLight(reflected,rough);
    vec3 c=lighting(albedo,metallic,rough,n,V,sun,direct,ambient,env*ao*(1.-.6*rough))+glow(uv);
    indirect=albedo*(1.-metallic)*ambient*exp(-dist*(.0015+.0045*weather.x+.006*weather.y+.023*weather.z));
    if(autoPaint||kind==14||kind==6){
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
                c*=.39+.61*smoothstep(-.4,.51,n.y);
                c+=albedo*(.035+.14*canopy)*day;
            }
        }
        float factor=kind==6?wet*.12+.83*damp:kind==14?.64:.32;
        float fres=.14+.86*pow(1.-sat(nv),2.6);
        c+=env*factor*fres*(1.-powder)*ao;
        if(autoPaint)c+=vec3(1.,.23,.035)*pow(1.-sat(nv),2.)*day*.114;
    }
    float night=1.-day;
    if(kind==6||kind==8||kind==9||kind==20||kind==10||kind==2||kind==7){
        c+=albedo*headlights(delta,longitudinal,right)*(.064+.936*night+storm*.27);
        if(kind==6){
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
    if(kind==16)c=vec3(4.5,.025,.013)*(1.+heading.w*2.);
    if(kind==17)c=vec3(1.,.89,.71)*(day*.95+night*6.);
    if(kind==13)c=vec3(1.8,.47,.036)*(.45+.55*night);
    color=vec4(haze(c,V,dist),1);
}

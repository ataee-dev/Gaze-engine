layout(binding=8) uniform sampler2D mrTex;
layout(binding=9) uniform sampler2D aoTex;
layout(binding=10) uniform sampler2D emissionTex;
layout(location=29) uniform vec2 opacity; // alpha factor, cutoff
layout(location=30) uniform vec4 params;  // metal, normal scale, AO strength, coat
layout(location=31) uniform vec4 emission;
layout(location=32) uniform vec4 dielectric;
layout(location=33) uniform ivec3 maps;
in vec4 tangent;
vec3 surfaceF0;
#ifdef GAZE_TRANSMISSION
float transmissionWeight;
#endif
#ifdef GAZE_SSR
layout(location=390) uniform bool separateAmbient;
vec3 ambientLobe;
layout(location=6) out vec3 fallbackSpecular;
layout(location=7) out vec3 specularGain;
bool captureLobe;
void clearLobe() {ambientLobe=fallbackSpecular=specularGain=vec3(0);captureLobe=true;}
#else
void clearLobe() {}
#endif
in vec4 vertexColor;
layout(location=120) uniform vec2 brdf[144];
vec2 integratedBRDF(float nv,float rough){
    if(filteredIBL())return directionalAlbedo(nv,rough).xy;
    vec2 p=clamp(vec2(nv,rough)*12.-.5,0.,10.999);
    int k=int(p.x)+12*int(p.y);
    vec2 f=fract(p);
    return mix(mix(brdf[k],brdf[k+1],f.x),mix(brdf[k+12],brdf[k+13],f.x),f.y);
}
vec3 glow(vec2 tc){
    return emission.rgb*(maps.z!=0?texture(emissionTex,mapUV(4,tc)).rgb:vec3(1));
}
float materialAO(vec2 tc){
    return maps.y!=0?mix(1.,texture(aoTex,mapUV(3,tc)).r,params.z):1.;
}
float filteredRoughness(vec3 n,float r){
    vec3 dx=dFdx(n),dy=dFdy(n);
    return sqrt(clamp(r*r+min(.12,.12*(dot(dx,dx)+dot(dy,dy))),.0036,1.));
}
vec3 lighting(vec3 base,float metal,float rough,vec3 n,vec3 v,vec3 l,
              vec3 direct,vec3 diffuseSky,vec3 specSky,vec3 incident){
#ifdef GAZE_HEIGHT
    float visibleHeight=heightVisibility(l);
    incident*=visibleHeight;
    direct*=visibleHeight;
#endif
    vec3 h=dot(v+l,v+l)>1.e-10?normalize(v+l):n;
    float nv=clamp(dot(n,v),.001,1.),nl=clamp(dot(n,l),0.,1.);
    float nh=clamp(dot(n,h),0.,1.),vh=clamp(dot(v,h),0.,1.);
    vec3 f0=mix(clamp(surfaceF0,0.,1.),base,metal);
    vec3 f=fresnel(f0,vh);
    vec3 diffuse=base*(1.-metal);
#ifdef GAZE_TRANSMISSION
    diffuse*=1.-transmissionWeight;
#endif
    vec3 spec=ggx(nh,nv,nl,rough)*f;
    vec3 result,body,rhoV;
    float transmitted=1.;
#ifdef GAZE_FABRIC
    if(strength>0. && nl>0.)spec=directionalGGX(h,v,l,nh,nv,nl,rough)*f;
#endif
#ifdef GAZE_COAT
    vec3 top=vec3(0);
    if(coatWeight>0.) {
        float vn=clamp(dot(coatN,v),.001,1.),ln=clamp(dot(coatN,l),0.,1.);
        float hn=clamp(dot(coatN,h),0.,1.);
        float transmission=1.-coatFresnel(vn);
        direct*=mix(1.,transmission*(1.-coatFresnel(ln)),coatWeight);
        // The hemispherical mean of Schlick Fresnel at F0=.04 is .04+.96/21.
        float baseVisibility=mix(1.,transmission*(1.-(.04+.96/21.)),coatWeight);
        diffuseSky*=baseVisibility;
        transmitted=baseVisibility;
        specSky*=baseVisibility;
        top=incident*(ln*coatWeight*coatFresnel(vh)*ggx(hn,vn,ln,coatR));
    }
#endif
    vec3 indirectBody;
    if(multipleScattering) {
        result=conserveEnergy(f0,spec,diffuse,nv,nl,rough,direct,diffuseSky,specSky,body,rhoV);
        indirectBody=diffuseSky*diffuse*(1.-rhoV);
    } else {
        result=direct*((1.-f)*diffuse/pi+spec);
        vec3 envF=f0+(max(vec3(1.-rough),f0)-f0)*pow(1.-nv,5.);
        vec2 ab=integratedBRDF(nv,rough);
        rhoV=f0*ab.x+ab.y;
        indirectBody=diffuseSky*diffuse*(1.-envF);
        body=direct*(1.-f)*diffuse/pi+diffuseSky*diffuse*(1.-envF);
        result+=diffuseSky*diffuse*(1.-envF)+specSky*(f0*ab.x+ab.y);
    }
#ifdef GAZE_FABRIC
    // Separate the diffuse part from surface reflection. A thin slab loses
    // light with optical depth. Transmitted flux exits diffusely on the back.
    if(scatter>0.) {
        float cosIn=abs(dot(n,l));
        vec3 tau=max(absorption.rgb,vec3(0))*max(absorption.w,0.);
        vec3 transmission=exp(-tau/max(.001,cosIn));
        vec3 back=incident*max(0.,-dot(n,l))*transmission*base/pi;
        back*=(1.-fresnel(f0,nv))*(1.-fresnel(f0,cosIn));
        vec3 delta=scatter*(back-transmission*body);
        result+=delta;
        body=body*scatter+delta;
        indirectBody*=1.-transmission*scatter;
    } else body=vec3(0);
    if(any(greaterThan(fuzz,vec3(0)))) {
        float ev=sheenEnergy(nv), el=sheenEnergy(nl);
        // Keep enough energy for the Charlie layer in both directions.
        vec3 retain=max(vec3(0),1.-fuzz*max(ev,el));
        result=result*retain+fuzz*(direct*charlie(nh,nv,nl)+diffuseSky*ev);
        body*=retain;
        indirectBody=indirectBody*retain+fuzz*diffuseSky*ev;
        rhoV*=retain;
    }
    scattered.rgb+=body;
#endif
#ifdef GAZE_SSR
    if(captureLobe) {
        // Record only the indirect specular contribution from the environment
        // evaluation. Direct highlights, diffuse light and emission stay intact.
        ambientLobe=indirectBody;
        fallbackSpecular=specSky*rhoV;
        specularGain=transmitted*rhoV;
        captureLobe=false;
    }
#endif
#ifdef GAZE_COAT
    if(layered)return result+top;
#endif
    if(params.w>0.){
        float coat=params.w*fresnel(vec3(.04),vh).r;
        result=result*(1.-coat)+coat*(direct*ggx(nh,nv,nl,max(.08,dielectric.w))+specSky);
    }
    return result;
}

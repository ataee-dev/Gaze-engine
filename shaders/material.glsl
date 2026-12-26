layout(binding=8) uniform sampler2D mrTex;
layout(binding=9) uniform sampler2D aoTex;
layout(binding=10) uniform sampler2D emissionTex;
layout(location=29) uniform vec2 opacity; // alpha factor, cutoff
layout(location=30) uniform vec4 params;  // metal, normal scale, AO strength, coat
layout(location=31) uniform vec4 emission;
layout(location=32) uniform vec4 dielectric;
layout(location=33) uniform ivec3 maps;
in vec4 tangent;
in vec4 vertexColor;
layout(location=120) uniform vec2 brdf[144];
vec2 integratedBRDF(float nv,float rough){
    vec2 p=clamp(vec2(nv,rough)*12.-.5,0.,10.999);
    int k=int(p.x)+12*int(p.y);
    vec2 f=fract(p);
    return mix(mix(brdf[k],brdf[k+1],f.x),mix(brdf[k+12],brdf[k+13],f.x),f.y);
}
const float pi=3.14159265;
vec3 glow(vec2 tc){
    return emission.rgb*(maps.z!=0?texture(emissionTex,tc).rgb:vec3(1));
}
float materialAO(vec2 tc){
    return maps.y!=0?mix(1.,texture(aoTex,tc).r,params.z):1.;
}
vec3 fresnel(vec3 f0,float vh){
    return f0+(1.-f0)*pow(clamp(1.-vh,0.,1.),5.);
}
// Height-correlated Smith visibility, including the 1/(4 N.L N.V) term.
float ggx(float nh,float nv,float nl,float rough){
    float a2=pow(rough,4.);
    float d=nh*nh*(a2-1.)+1.;
    float gv=nl*sqrt(nv*nv*(1.-a2)+a2);
    float gl=nv*sqrt(nl*nl*(1.-a2)+a2);
    return a2/(pi*d*d)*.5/max(.00001,gv+gl);
}
float filteredRoughness(vec3 n,float r){
    vec3 dx=dFdx(n),dy=dFdy(n);
    return sqrt(clamp(r*r+min(.12,.12*(dot(dx,dx)+dot(dy,dy))),.0036,1.));
}
vec3 lighting(vec3 base,float metal,float rough,vec3 n,vec3 v,vec3 l,
              vec3 direct,vec3 diffuseSky,vec3 specSky){
    vec3 h=normalize(v+l);
    float nv=clamp(dot(n,v),.001,1.),nl=clamp(dot(n,l),0.,1.);
    float nh=clamp(dot(n,h),0.,1.),vh=clamp(dot(v,h),0.,1.);
    vec3 f0=mix(clamp(dielectric.rgb,0.,1.),base,metal);
    vec3 f=fresnel(f0,vh);
    vec3 diffuse=base*(1.-metal);
    vec3 spec=ggx(nh,nv,nl,rough)*f;
    vec3 result=direct*((1.-f)*diffuse/pi+spec);
    vec3 envF=f0+(max(vec3(1.-rough),f0)-f0)*pow(1.-nv,5.);
    vec2 ab=integratedBRDF(nv,rough);
    result+=diffuseSky*diffuse*(1.-envF)+specSky*(f0*ab.x+ab.y);
    if(params.w>0.){
        float coat=params.w*fresnel(vec3(.04),vh).r;
        result=result*(1.-coat)+coat*(direct*ggx(nh,nv,nl,max(.08,dielectric.w))+specSky);
    }
    return result;
}

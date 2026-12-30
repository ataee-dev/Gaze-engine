layout(location=110) uniform bool multipleScattering;
layout(std430,binding=6) readonly buffer DirectionalAlbedo { vec4 albedoLut[]; };
vec4 directionalAlbedo(float cosine,float roughnessValue) {
    vec2 p=clamp(vec2(cosine,roughnessValue),0.,1.)*63.;
    ivec2 ij=min(ivec2(p),ivec2(62));
    vec2 t=p-vec2(ij);
    int k=ij.x+64*ij.y;
    return mix(mix(albedoLut[k],albedoLut[k+1],t.x),
               mix(albedoLut[k+64],albedoLut[k+65],t.x),t.y);
}
// Kulla-Conty multiple scattering with a reciprocal diffuse term. The
// outgoing and incident transmission factors share a cosine-weighted mean.
vec3 conserveEnergy(vec3 f0,vec3 single,vec3 diffuse,float nv,float nl,float rough,
                    vec3 direct,vec3 diffuseSky,vec3 specSky,out vec3 body,out vec3 rhoV) {
    vec4 ev=directionalAlbedo(nv,rough);
    vec4 el=directionalAlbedo(nl,rough);
    float vLoss=max(0.,1.-ev.x-ev.y),lLoss=max(0.,1.-el.x-el.y);
    float mean=clamp(ev.z+ev.w,0.,1.);
    vec3 fAvg=f0+(1.-f0)/21.;
    vec3 multi=fAvg*fAvg*mean/max(vec3(1.e-6),1.-fAvg*(1.-mean));
    vec3 ms=multi*(vLoss*lLoss/(3.14159265*max(.00001,1.-mean)));
    rhoV=min(vec3(1),f0*ev.x+ev.y+multi*vLoss);
    vec3 rhoL=min(vec3(1),f0*el.x+el.y+multi*lLoss);
    vec3 rhoMean=min(vec3(1),f0*ev.z+ev.w+multi*(1.-mean));
    vec3 kd=diffuse*(1.-rhoV);
    vec3 lambert=kd*(1.-rhoL)/max(vec3(.00001),1.-rhoMean)/3.14159265;
    body=direct*lambert+diffuseSky*kd;
    return direct*(lambert+single+ms)+diffuseSky*kd+specSky*rhoV;
}

#ifdef GAZE_IBL
layout(binding=16) uniform samplerCube filteredRadiance;
layout(binding=17) uniform samplerCube diffuseIrradiance;
layout(location=111) uniform vec3 iblSettings; // last mip or zero, cos(yaw), sin(yaw)
bool filteredIBL(){return iblSettings.x>0.;}
vec3 orientEnvironment(vec3 d) {
    return vec3(d.x*iblSettings.y-d.z*iblSettings.z,d.y,d.z*iblSettings.y+d.x*iblSettings.z);
}
void environmentLobes(vec3 n,vec3 r,float rough,float ao,float nv,inout vec3 skyDiffuse,inout vec3 skySpec) {
    if(!filteredIBL())return;
    skyDiffuse=textureLod(diffuseIrradiance,orientEnvironment(n),0.).rgb*ao;
    float specularAO=clamp(pow(nv+ao,exp2(-16.*rough-1.))-1.+ao,0.,1.);
    vec3 refl=orientEnvironment(r);
    vec3 filtered=textureLod(filteredRadiance,refl,rough*iblSettings.x).rgb;
    // At alpha=1 the GGX PDF is constant in light directions. Its cosine-
    // weighted integral equals the diffuse convolution along R. Use the
    // higher-resolution result as the last mip approaches one texel per face.
    if(rough>.72)filtered=mix(filtered,textureLod(diffuseIrradiance,refl,0.).rgb,smoothstep(.72,1.,rough));
    skySpec=filtered*specularAO;
}
#else
bool filteredIBL(){return false;}
void environmentLobes(vec3 n,vec3 r,float rough,float ao,float nv,inout vec3 diffuse,inout vec3 spec) {}
#endif

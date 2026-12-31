vec3 clearcoatEnvironment(vec3 v,float ao,float skyScale) {
#ifdef GAZE_COAT
    if(coatWeight<=0.)return vec3(0);
    float nv=clamp(dot(coatN,v),.001,1.);
    vec3 refl=reflect(-v,coatN);
    vec2 st=vec2(.638+atan(refl.x,-refl.z)*.159155,.532-asin(clamp(refl.y,-1.,1.))*.31831);
    vec3 spec=textureLod(hdr,st,float(textureQueryLevels(hdr)-1)*coatR).rgb*.16*vec3(1,.89,.8)*ao;
#ifdef GAZE_PLANET
    if(planetState.x>0.)spec=atmosphereReflection(refl,skySource(solar.xyz),coatR)*ao;
#endif
#ifdef GAZE_CLOUD_FIELD
    spec=skyClouds(spec,refl,coatR);
#endif
    vec3 unused=vec3(0);
    environmentLobes(coatN,refl,coatR,ao,nv,unused,spec);
    vec2 ab=integratedBRDF(nv,coatR);
    return coatWeight*localReflection(P,refl,coatR,ao,spec*skyScale)*(.04*ab.x+ab.y);
#else
    return vec3(0);
#endif
}

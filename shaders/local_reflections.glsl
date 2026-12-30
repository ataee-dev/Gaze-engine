#ifdef GAZE_LOCAL
layout(binding=27) uniform samplerCubeArray localMaps;
layout(location=300) uniform ivec3 localConfig; // count, last mip, box projection
layout(location=301) uniform vec4 volumeData[40];
vec3 localReflection(vec3 p,vec3 r,float rough,float ao,vec3 fallback) {
    vec3 sum=vec3(0);
    float mass=0.;
    for(int i=0;i<localConfig.x;++i) {
        int base=i*5;
        vec4 capture=volumeData[base];
        vec3 edge=min(p-volumeData[base+3].xyz,volumeData[base+4].xyz-p);
        float distanceInside=min(edge.x,min(edge.y,edge.z));
        if(distanceInside<=0.)continue;
        float weight=smoothstep(0.,capture.w,distanceInside);
        vec3 lookup=r;
        if(localConfig.z!=0) {
            vec3 bound=mix(volumeData[base+1].xyz,volumeData[base+2].xyz,greaterThanEqual(r,vec3(0)));
            vec3 t=abs(bound-p)/max(abs(r),vec3(1.e-7));
            vec3 hit=p+r*min(t.x,min(t.y,t.z));
            lookup=hit-capture.xyz;
        }
        sum+=weight*textureLod(localMaps,vec4(lookup,float(i)),rough*float(localConfig.y)).rgb;
        mass+=weight;
    }
    return mix(fallback,ao*sum/max(mass,1.e-8),min(1.,mass));
}
#else
vec3 localReflection(vec3 p,vec3 r,float rough,float ao,vec3 fallback) {return fallback;}
#endif

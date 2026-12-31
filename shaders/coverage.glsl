#ifdef GAZE_SPECULAR
layout(binding=24) uniform sampler2D specularMap;
layout(binding=25) uniform sampler2D specularColorMap;
layout(location=291) uniform ivec2 specularMaps;
#endif
vec3 specularModulation(vec2 tc) {
    vec3 gain=vec3(1);
#ifdef GAZE_SPECULAR
    if(specularMaps.x!=0)gain*=texture(specularMap,mapUV(11,tc)).a;
    if(specularMaps.y!=0)gain*=texture(specularColorMap,mapUV(12,tc)).rgb;
#endif
    return gain;
}
#ifdef GAZE_DEPTH_PEEL
layout(binding=5,r32f) readonly uniform image2D lowerBound;
#endif
void writeSurface(vec3 radiance,float alpha) {
    if(materialFlags.y==0) {
        color=vec4(radiance,1);
        return;
    }
#ifdef GAZE_DEPTH_PEEL
    if(materialFlags.y>1) {
        float z=gl_FragCoord.z;
        if(alpha<=0.)discard;
        if(materialFlags.y>2) {
            float selected=imageLoad(lowerBound,ivec2(gl_FragCoord.xy)).r;
            if(materialFlags.y==5?z!=selected:z<=selected)discard;
        }
        if(materialFlags.y<4) {
            color=vec4(0.);
            geometry=vec4(z);
            return;
        }
    }
#endif
    // Weighted, blended order-independent transparency. The second buffer
    // stores the product of the transmittances via indexed blending.
    alpha=clamp(alpha,0.,1.);
    float z=1./gl_FragCoord.w;
    float weight=clamp(pow(alpha+.01,3.)*10./(.01+pow(.05*z,3.)),.01,100.);
    color=vec4(radiance,1)*alpha*weight;
    geometry=vec4(alpha);
}

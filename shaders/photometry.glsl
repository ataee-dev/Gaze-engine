#ifdef GAZE_EMITTERS
struct Emitter {
    vec4 positionRange, powerType, axisOuter, rightWidth, upHeight, params;
};
layout(std430,binding=1) readonly buffer Lights { Emitter emitters[]; };
layout(std430,binding=2) readonly buffer Photometry { float cd[]; };
layout(location=104) uniform ivec2 lightConfig; // count, area grid

float luminousIntensity(Emitter e,vec3 ray) {
    if(e.params.y<0.)return 1.;
    vec2 h=vec2(dot(ray,e.rightWidth.xyz),dot(ray,e.upHeight.xyz));
    float azimuth=dot(h,h)<1.e-10?0.:mod(degrees(atan(h.y,h.x))+360.,360.);
    float polar=degrees(acos(clamp(dot(ray,e.axisOuter.xyz),-1.,1.)));
    vec2 p=clamp(vec2(polar,azimuth),vec2(0),vec2(180,360));
    ivec2 i=min(ivec2(p),ivec2(179,359));
    int k=int(e.params.y)*65341+i.y*181+i.x;
    vec2 t=p-vec2(i);
    return mix(mix(cd[k],cd[k+1],t.x),mix(cd[k+181],cd[k+182],t.x),t.y);
}
#endif

#ifdef GAZE_PRECIPITATION
layout(location=352) uniform vec4 weatherGrid; // metre origin, cells per metre, enabled
layout(location=353) uniform vec4 drops; // rain, snow, impacts, time
layout(binding=4,rgba32f) readonly uniform image2D groundMass;
vec4 exposedSurface(vec2 xz) {
    vec2 coord=(xz-weatherGrid.xy)*vec2(1.,-1.)*weatherGrid.z;
    ivec2 size=imageSize(groundMass),p=ivec2(floor(coord))+size/2;
    if(any(lessThan(p,ivec2(0))) || any(greaterThanEqual(p,size)))return vec4(0);
    return imageLoad(groundMass,p);
}
// Rain and ripple shading share the same world cell, impact and clock.
// Each cycle draws a fresh impact within the cell.
float streamHash(vec2 c) {
    vec3 q=fract(c.xyx*vec3(.1031,.103,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
vec3 rainStream(vec2 cell) {
    float phase=drops.w/1.16+streamHash(cell+7.13);
    vec2 key=cell+floor(phase)*vec2(8.13,3.54);
    vec2 hit=vec2(streamHash(key+.435),streamHash(key+16.26));
    return vec3((cell+.12+.76*hit)*.25,fract(phase)*1.16);
}
#ifdef GAZE_PRECIPITATION_SURFACE
vec2 weatherOn(vec3 p,float up,vec2 base) {
    vec4 ground=exposedSurface(p.xz);
    float reach=max(abs(p.x-weatherGrid.x),abs(p.z-weatherGrid.y));
    float exposure=(1.-smoothstep(.055,.16,abs(ground.z-p.y)))*smoothstep(.12,.83,up);
    return mix(ground.xy*exposure,base,smoothstep(27.,32.,reach));
}
vec2 rainWave(vec2 xz) {
    vec2 cell=floor(xz*4.);
    if(streamHash(cell+22.9)>=drops.x)return vec2(0.);
    vec3 flow=rainStream(cell);
    float age=flow.z-.92;
    if(age<0.)return vec2(0.);
    vec2 delta=xz-flow.xy;
    float r=length(delta);
    float t=(r-.43*age)*116.;
    float envelope=exp(-.34*t*t)*(1.-age/.24);
    vec2 edge=min(fract(xz*4.),1.-fract(xz*4.));
    return delta*(.13*envelope*sin(t)*smoothstep(0.,.09,min(edge.x,edge.y))/max(.002,r));
}
#endif
#endif

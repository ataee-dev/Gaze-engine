#ifdef GAZE_FABRIC
layout(location=115) uniform vec4 fiber; // strength, rotation, sheen width, subsurface weight
layout(location=116) uniform vec4 velvet; // sheen RGB, diffusion radius
layout(location=117) uniform vec4 absorption; // extinction, thickness
layout(location=118) uniform ivec3 fiberMaps;
layout(location=119) uniform bool fabricEnabled;
layout(binding=21) uniform sampler2D directionMap;
layout(binding=22) uniform sampler2D sheenMap;
layout(binding=23) uniform sampler2D sheenRoughMap;
layout(std430,binding=7) readonly buffer SheenAlbedo { float sheenLut[]; };
layout(location=5) out vec4 scattered;
vec3 axisT,axisB,fuzz;
float strength,width,scatter;
void prepareFabric(vec3 n,vec3 p,vec2 tc,vec4 frame,float metallic) {
    frame=basisFor(8,frame);
    vec3 t=frame.xyz;
    float hand=sign(frame.w);
    if(hand==0.) {
        vec2 a=dFdx(mapUV(8,tc)),b=dFdy(mapUV(8,tc));
        hand=sign(a.x*b.y-a.y*b.x);
        t=(dFdx(p)*b.y-dFdy(p)*a.y)*hand;
    }
    t-=n*dot(n,t);
    if(dot(t,t)<1.e-14) {
        hand=1.;
        t=cross(abs(n.y)<.98?vec3(0,1,0):vec3(1,0,0),n);
    }
    t=normalize(t);
    vec3 d=fiberMaps.x!=0?texture(directionMap,mapUV(8,tc)).rgb:vec3(1,.5,1);
    vec2 dir=d.xy*2.-1.;
    if(dot(dir,dir)<.0001)dir=vec2(1,0);
    float c=cos(fiber.y),s=sin(fiber.y);
    dir=mat2(c,s,-s,c)*normalize(dir);
    axisT=t*dir.x+cross(n,t)*hand*dir.y;
    axisB=cross(n,axisT);
    strength=fabricEnabled?clamp(fiber.x*d.z,0.,1.):0.;
    fuzz=fabricEnabled?clamp(velvet.rgb,0.,1.):vec3(0);
    if(fiberMaps.y!=0)fuzz*=texture(sheenMap,mapUV(9,tc)).rgb;
    width=clamp(fiber.z*(fiberMaps.z!=0?texture(sheenRoughMap,mapUV(10,tc)).a:1.),.07,1.);
    scatter=fabricEnabled?clamp(fiber.w,0.,1.)*(1.-metallic):0.;
    scattered.a=scatter>0.?velvet.w:0.;
}
float directionalGGX(vec3 h,vec3 v,vec3 l,float nh,float nv,float nl,float rough) {
    vec2 alpha=vec2(mix(rough*rough,1.,strength*strength),rough*rough);
    vec3 hScaled=vec3(vec2(dot(h,axisT),dot(h,axisB))/alpha,nh);
    float q=dot(hScaled,hScaled);
    float d=1./(3.14159265*alpha.x*alpha.y*q*q);
    float gv=nl*length(vec3(alpha*vec2(dot(v,axisT),dot(v,axisB)),nv));
    float gl=nv*length(vec3(alpha*vec2(dot(l,axisT),dot(l,axisB)),nl));
    return d*.5/max(.00001,gv+gl);
}
vec3 environmentReflection(vec3 n,vec3 v,float rough) {
    // Stretch along the brush axis in the single-prefilter approximation.
    vec3 bent=v-axisT*dot(axisT,v);
    if(strength>0. && dot(bent,bent)>1.e-6)
        n=normalize(mix(n,normalize(bent),strength*(1.-rough)));
    return reflect(-v,n);
}
float sheenEnergy(float cosine) {
    vec2 p=vec2(cosine,width)*31.;
    ivec2 ij=min(ivec2(p),ivec2(30));
    int k=ij.x+32*ij.y;
    vec2 f=p-vec2(ij);
    return mix(mix(sheenLut[k],sheenLut[k+1],f.x),mix(sheenLut[k+32],sheenLut[k+33],f.x),f.y);
}
float charlie(float nh,float nv,float nl) {
    float a=1./(width*width);
    return (2.+a)*pow(max(0.,1.-nh*nh),.5*a)/(8.*3.14159265*(nv+nl-nv*nl));
}
bool enterMedium(float nl) {return scatter>0. && nl<0.;}
#else
void prepareFabric(vec3 n,vec3 p,vec2 tc,vec4 frame,float metallic) {}
bool enterMedium(float nl) {return false;}
vec3 environmentReflection(vec3 n,vec3 v,float rough) {return reflect(-v,n);}
#endif

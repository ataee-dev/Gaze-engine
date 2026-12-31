#ifdef GAZE_COAT
layout(binding=18) uniform sampler2D coatWeightMap;
layout(binding=19) uniform sampler2D coatRoughMap;
layout(binding=20) uniform sampler2D coatNormalMap;
layout(location=112) uniform ivec3 coatMaps;
layout(location=113) uniform vec3 finish; // normal scale, flake coverage and size in object units
layout(location=114) uniform bool layered;
in vec3 objectPoint;
vec3 coatN;
float coatWeight,coatR;
float coatFresnel(float cosine) {
    return .04+.96*pow(1.-clamp(cosine,0.,1.),5.);
}
vec3 randomFlake(vec3 cell) {
    uvec3 p=uvec3(ivec3(cell));
    p=p*1664525u+1013904223u;
    p.x+=p.y*p.z;p.y+=p.z*p.x;p.z+=p.x*p.y;
    p^=p>>16u;
    p.x+=p.y*p.z;p.y+=p.z*p.x;p.z+=p.x*p.y;
    return vec3(p)/4294967296.;
}
void prepareCoat(vec3 normal,vec3 p,vec2 tc,vec4 tangentFrame,vec2 factors,
                 inout vec3 baseN,inout float rough,inout float metal) {
    coatWeight=0.;coatN=normal;coatR=.1;
    if(!layered || (factors.x<=0.&&finish.y<=0.))return;
    coatWeight=clamp(factors.x*(coatMaps.x!=0?texture(coatWeightMap,mapUV(5,tc)).r:1.),0.,1.);
    coatR=factors.y*(coatMaps.y!=0?texture(coatRoughMap,mapUV(6,tc)).g:1.);
    if(coatMaps.z!=0) {
        tangentFrame=basisFor(7,tangentFrame);
        vec3 t=tangentFrame.xyz;
        float hand=sign(tangentFrame.w);
        if(abs(hand)<.5) {
            vec2 a=dFdx(mapUV(7,tc)),b=dFdy(mapUV(7,tc));
            vec3 tx=dFdx(p),ty=dFdy(p);
            hand=sign(a.x*b.y-a.y*b.x);
            t=(tx*b.y-ty*a.y)*hand;
        }
        t-=normal*dot(t,normal);
        if(dot(t,t)>.0000001) {
            t=normalize(t);
            vec3 m=texture(coatNormalMap,mapUV(7,tc)).xyz*2.-1.;
            m.xy*=finish.x;
            coatN=normalize(mat3(t,cross(normal,t)*hand,normal)*m);
        }
    }
    vec3 dx=dFdx(coatN),dy=dFdy(coatN);
    coatR=sqrt(clamp(coatR*coatR+min(.12,.12*(dot(dx,dx)+dot(dy,dy))),.0016,1.));
    if(finish.y>0.) {
        vec3 cell=objectPoint/max(.00001,finish.z);
        vec3 f=randomFlake(floor(cell));
        float footprint=max(length(dFdx(cell)),length(dFdy(cell)));
        float resolved=1.-smoothstep(.25,1.2,footprint);
        // Fade unresolved flakes to their mean coverage. Coverage redistributes
        // the base lobe and never adds light to an unlit surface.
        float coverage=mix(finish.y,float(f.z<finish.y),resolved);
        vec3 axis=normalize(cross(abs(baseN.y)<.98?vec3(0,1,0):vec3(1,0,0),baseN));
        vec3 tilt=axis*(f.x-.5)+cross(baseN,axis)*(f.y-.5);
        baseN=normalize(baseN+.62*tilt*coverage*resolved);
        metal=mix(metal,1.,coverage);
        rough=mix(rough,mix(.32,.17,resolved),coverage);
    }
}
bool facingLight(float nl,vec3 l) {
    return enterMedium(nl) || nl>0. || (coatWeight>0. && dot(coatN,l)>0.);
}
#else
bool facingLight(float nl,vec3 l) { return enterMedium(nl) || nl>0.; }
void prepareCoat(vec3 normal,vec3 p,vec2 tc,vec4 frame,vec2 factors,
                 inout vec3 baseN,inout float rough,inout float metal) {}
#endif

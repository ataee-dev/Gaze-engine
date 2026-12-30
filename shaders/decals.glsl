#ifdef GAZE_DECALS
struct Projector {
    vec4 center,axis,up,facing,tint,params;
};
layout(std140,binding=0) uniform Projectors { Projector marks[64]; };
layout(binding=GAZE_DECALS) uniform sampler2DArray decalAtlas;
layout(location=373) uniform ivec3 markState; // count, receiver id, debug
float surfaceMarks(vec3 pos,vec3 geometric,inout vec3 base,inout vec3 n,inout float rough,inout float metal) {
    vec3 dx=dFdx(pos),dy=dFdy(pos);
    float coverage=0.;
    for(int i=0;i<markState.x;i++) {
        Projector p=marks[i];
        if(p.facing.w>=0. && p.facing.w!=float(markState.y))continue;
        vec3 rel=pos-p.center.xyz;
        vec3 q=vec3(dot(rel,p.axis.xyz),dot(rel,p.up.xyz),dot(rel,p.facing.xyz));
        if(any(greaterThan(abs(q),vec3(.5))))continue;
        float angle=dot(geometric,normalize(p.facing.xyz));
        if(angle<=p.center.w)continue;
        float weight=smoothstep(p.center.w,min(1.,p.center.w+.16),angle);
        weight*=1.-smoothstep(.38,.5,abs(q.z));
        if(p.axis.w>0.)weight*=1.-smoothstep(.5-p.axis.w,.5,max(abs(q.x),abs(q.y)));
        vec2 du=vec2(dot(dx,p.axis.xyz),dot(dx,p.up.xyz));
        vec2 dv=vec2(dot(dy,p.axis.xyz),dot(dy,p.up.xyz));
        vec3 uvw=vec3(q.xy+.5,2.*p.up.w);
        vec4 paint=textureGrad(decalAtlas,uvw,du,dv);
        if(paint.a<.0001)continue;
        vec4 mask=textureGrad(decalAtlas,uvw+vec3(0,0,1),du,dv)/paint.a;
        float a=clamp(weight*paint.a*p.tint.a,0.,1.);
        vec3 ink=clamp(paint.rgb/paint.a*p.tint.rgb,0.,1.);
        base=mix(base,p.params.w>0.?base*ink:ink,a);
        // Mix GGX alpha (perceptual roughness squared). Dielectric F0
        // remains the receiver's. Metal coverage changes the diffuse split.
        float r=clamp(mask.z*p.params.x,.06,1.);
        rough=sqrt(mix(rough*rough,r*r,a));
        metal=mix(metal,mask.w*p.params.y,a);
        // Re-orient the projected slope about the existing shading normal.
        vec3 t=p.axis.xyz-n*dot(n,p.axis.xyz);
        if(dot(t,t)>1.e-12) {
            t=normalize(t);
            vec2 slope=mask.xy*(p.params.z*a);
            n=normalize(n*sqrt(max(.001,1.-dot(slope,slope)))+slope.x*t+slope.y*cross(n,t));
        }
        coverage+=a*(1.-coverage);
    }
    return coverage;
}
#endif

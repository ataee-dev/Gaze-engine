#ifdef GAZE_TERRAIN
// Ground materials are opaque dielectrics. Reuse the eight 2D slots normally
// occupied by base, normal, MR, AO, emission and the three coat textures.
#ifndef GAZE_COAT
layout(binding=18) uniform sampler2D coatWeightMap;
layout(binding=19) uniform sampler2D coatRoughMap;
layout(binding=20) uniform sampler2D coatNormalMap;
#endif
layout(location=400) uniform ivec4 groundMode; // active, triplanar, height blend, diagnostic
layout(location=401) uniform vec4 groundScale;
layout(location=402) uniform vec4 groundRough;
struct SoilSample {vec4 color;vec3 slope;float rough;};

void projectSoil(inout SoilSample s,sampler2D base,sampler2D bumpMap,float amount,
                 vec3 p,vec3 dx,vec3 dy,vec3 u,vec3 v,float variation) {
    if(amount<.0005)return;
    vec2 uv=vec2(dot(p,u),dot(p,v));
    vec2 gx=vec2(dot(dx,u),dot(dx,v)),gy=vec2(dot(dy,u),dot(dy,v));
    vec4 c=textureGrad(base,uv,gx,gy);
    vec4 n=textureGrad(bumpMap,uv,gx,gy);
    // Mix a second rotated frequency in world space. Rotate the tangent
    // gradient back into the first projection before combining normals.
    mat2 turn=mat2(.8,.6,-.6,.8);
    mat2 warp=turn*.473;
    vec2 q=warp*uv+vec2(.34,.23);
    vec4 c2=textureGrad(base,q,warp*gx,warp*gy);
    vec4 n2=textureGrad(bumpMap,q,warp*gx,warp*gy);
    vec2 slope=mix(n.xy*2.-1.,transpose(turn)*(n2.xy*2.-1.),variation);
    s.color+=amount*mix(c,c2,variation);
    s.slope+=amount*(u*slope.x+v*slope.y);
    s.rough+=amount*mix(n.a,n2.a,variation);
}
SoilSample sampleGround(sampler2D base,sampler2D bumpMap,vec3 p,vec3 dx,vec3 dy,vec3 normal,
                        vec3 axes,float coverage,float scale,float variation) {
    SoilSample s=SoilSample(vec4(0.),vec3(0.),0.);
    if(coverage<=0.)return s;
    vec3 X=vec3(1,0,0),Y=vec3(0,1,0),Z=vec3(0,0,1);
    p/=scale;dx/=scale;dy/=scale;
    projectSoil(s,base,bumpMap,axes.y,p,dx,dy,X,-Z,variation);
    projectSoil(s,base,bumpMap,axes.x,p,dx,dy,-sign(normal.x)*Z,Y,variation);
    projectSoil(s,base,bumpMap,axes.z,p,dx,dy,sign(normal.z)*X,Y,variation);
    return s;
}
vec4 groundSurface(vec3 normal,inout vec3 albedo,inout vec3 n,inout float rough) {
    vec3 axes=pow(abs(normal),vec3(4));
    axes=groundMode.y!=0?axes/dot(axes,vec3(1)):vec3(0,1,0);
    vec3 dx=dFdx(P),dy=dFdy(P);
    vec4 w=max(vertexColor,vec4(0));
    float v=.08+.49*noise(P.xz*.18);
    SoilSample a=sampleGround(diffuse,normalTex,P,dx,dy,normal,axes,w.x,groundScale.x,v);
    SoilSample b=sampleGround(mrTex,aoTex,P,dx,dy,normal,axes,w.y,groundScale.y,v);
    SoilSample c=sampleGround(emissionTex,coatWeightMap,P,dx,dy,normal,axes,w.z,groundScale.z,v);
    SoilSample d=sampleGround(coatRoughMap,coatNormalMap,P,dx,dy,normal,axes,w.w,groundScale.w,v);
    if(groundMode.z!=0) {
        vec4 height=vec4(a.color.a,b.color.a,c.color.a,d.color.a);
        vec4 level=w+height*.31;
        float peak=max(max(level.x,level.y),max(level.z,level.w));
        w*=max(level-peak+.39,vec4(0));
    }
    w/=max(dot(w,vec4(1)),1.e-6);
    albedo=a.color.rgb*w.x+b.color.rgb*w.y+c.color.rgb*w.z+d.color.rgb*w.w;
    vec3 slope=a.slope*w.x+b.slope*w.y+c.slope*w.z+d.slope*w.w;
    n=normalize(normal+slope-normal*dot(normal,slope));
    rough=clamp(dot(w*groundRough,vec4(a.rough,b.rough,c.rough,d.rough)),.06,1.);
    return w;
}
#endif

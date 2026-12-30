#ifdef GAZE_HEIGHT
layout(binding=26) uniform sampler2D heightTex;
layout(location=292) uniform vec4 relief;
in float reliefWorld;
vec2 reliefShift,hitUV,dxUV,dyUV;
vec3 gradU,gradV,reliefN;
float hitDepth;
float layer(vec2 tc) {
    return 1.-textureGrad(heightTex,tc,dxUV,dyUV).r;
}
vec2 slope(vec3 d) {
    return vec2(dot(gradU,d),dot(gradV,d))*reliefWorld/max(.065,dot(reliefN,d));
}
void traceRelief(vec3 p,vec2 tc,vec3 n,vec3 v) {
    reliefShift=vec2(0);
    if(relief.y<.5)return;
    reliefN=n;
    dxUV=dFdx(tc);dyUV=dFdy(tc);
    vec3 dp=dFdx(p),dq=dFdy(p);
    float det=dot(cross(dp,dq),n);
    // Dual basis converts a displacement in metres to differential UV,
    // including non-square texture footprints and nonuniform mesh scales.
    vec3 du=cross(dq,n),dv=cross(n,dp);
    float invDet=abs(det)>1.e-14?1./det:0.;
    gradU=(du*dxUV.x+dv*dyUV.x)*invDet;
    gradV=(du*dxUV.y+dv*dyUV.y)*invDet;
    hitUV=tc;
    hitDepth=layer(tc);
    if(relief.y!=2. || dot(v,n)<=0. || hitDepth<=0.)return;
    vec2 ray=-slope(v);
    int count=int(mix(relief.z,max(6.,relief.z*.35),clamp(dot(n,v),0.,1.)));
    float a=0.,b=1.;
    for(int i=1;i<=count;++i) {
        float t=float(i)/float(count);
        if(t>=layer(tc+t*ray)){ b=t;break; }
        a=t;
    }
    for(int j=0;j<5;++j) {
        float mid=.5*(a+b);
        if(mid>=layer(tc+mid*ray))b=mid;else a=mid;
    }
    hitDepth=.5*(a+b);
    reliefShift=hitDepth*ray;
    hitUV+=reliefShift;
}
vec3 heightNormal(vec3 n) {
    if(relief.y<.5)return n;
    vec2 stepUV=1./vec2(textureSize(heightTex,0));
    vec2 du=vec2(stepUV.x,0),dv=vec2(0,stepUV.y);
    vec2 change=.5*vec2(layer(hitUV+du)-layer(hitUV-du),layer(hitUV+dv)-layer(hitUV-dv))/stepUV;
    return normalize(n+reliefWorld*(gradU*change.x+gradV*change.y));
}
float heightVisibility(vec3 l) {
    if(relief.y<1.5 || relief.w<1. || hitDepth<.01 || dot(reliefN,l)<=0.)return 1.;
    vec2 ray=slope(l);
    float block=0.;
    for(int i=1;i<=int(relief.w);++i) {
        float t=hitDepth*float(i)/relief.w;
        float obstruction=hitDepth-t-layer(hitUV+ray*t);
        block=max(block,(obstruction-.012)/max(.02,t));
    }
    return 1.-smoothstep(.0,.32,block);
}
#else
void traceRelief(vec3 p,vec2 tc,vec3 n,vec3 v) {}
vec3 heightNormal(vec3 n) { return n; }
#endif

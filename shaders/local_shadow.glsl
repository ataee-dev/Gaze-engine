#if defined(GAZE_LOCAL_SHADOWS) && defined(GAZE_EMITTERS)
layout(binding=29) uniform sampler2D spotAtlas;
layout(binding=30) uniform samplerCubeArray pointDepth;
layout(location=349) uniform ivec3 shadowBudget; // side, atlas columns, filtering

float largestComponent(vec3 p) {
    vec3 a=abs(p);
    return max(a.x,max(a.y,a.z));
}
const float localNear=.035;
float lightDepth(float d,float limit) {
    return d>=1.?1.e8:localNear*limit/(limit-d*(limit-localNear));
}
float cubeOcclusion(Emitter e,vec3 p,float limit) {
    float z=textureLod(pointDepth,vec4(p,-e.params.w-1.),0.).r;
    return lightDepth(z,limit);
}
float emitterVisibility(Emitter e,vec3 pos,vec3 n) {
    int slot=int(e.params.w);
    if(slot==0)return 1.;
    vec3 p=pos-e.positionRange.xyz;
    float limit=e.positionRange.w>0.?min(e.positionRange.w,1400.):1400.;
    float dist=length(p);
    float px=2./float(shadowBudget.x);
    if(dist<localNear || dist>limit)return 1.;
    float facing=dot(-p,n)/dist;
    vec3 normal=facing<0.?-n:n;
    float normalBias=.55*sqrt(max(0.,1.-facing*facing));
    if(slot>0) {
        float z=dot(p,e.axisOuter.xyz);
        if(z<localNear)return 1.;
        float slope=sqrt(max(0.,1.-e.axisOuter.w*e.axisOuter.w))/e.axisOuter.w;
        float unit=z*slope*px;
        vec3 q=p+normal*normalBias*unit;
        z=dot(q,e.axisOuter.xyz);
        vec2 st=.5+.5*vec2(dot(q,e.rightWidth.xyz),dot(q,e.upHeight.xyz))/(z*slope);
        if(any(greaterThan(abs(st-.5),vec2(.5))))return 1.;
        int side=shadowBudget.x,cols=shadowBudget.y,tile=slot-1;
        ivec2 start=ivec2(tile%cols,tile/cols)*side;
        vec2 uv=st*float(side)-.5;
        int radius=shadowBudget.z==0?0:1;
        float sum=0.,weight=0.;
        for(int y=-radius;y<=radius;y++)for(int x=-radius;x<=radius;x++) {
            ivec2 tc=clamp(ivec2(floor(uv+.5))+ivec2(x,y),ivec2(0),ivec2(side-1));
            vec2 delta=vec2(tc)-uv;
            vec2 w=1.5-abs(delta);
            float d=texelFetch(spotAtlas,start+tc,0).r;
            vec3 ray=q+unit*(e.rightWidth.xyz*delta.x+e.upHeight.xyz*delta.y);
            float t=dot(normal,q)/min(-.0001,dot(normal,ray));
            float receiver=z*clamp(t,.95,1.05);
            sum+=w.x*w.y*step(receiver-.22*unit-.0004,lightDepth(d,limit));
            weight+=w.x*w.y;
        }
        return sum/max(weight,.00001);
    }
    float unit=px*largestComponent(p);
    vec3 q=p+normal*normalBias*unit;
    float bias=.45*unit+.00045;
    if(shadowBudget.z==0)return step(largestComponent(q)-bias,cubeOcclusion(e,q,limit));
    // Search in the projected aperture for a mean blocker distance.
    // The penumbra at the receiver grows with its separation from that blocker.
    bool area=e.powerType.w==3.;
    vec3 axis=normalize(q);
    vec3 right=normalize(cross(axis,abs(axis.y)<.98?vec3(0,1,0):vec3(1,0,0)));
    vec3 up=cross(right,axis);
    vec3 u=unit*right,v=unit*up;
    if(area) {
        float total=0.,count=0.;
        for(int i=0;i<16;++i) {
            vec2 uv=(vec2(i%4,i/4)-1.5)*.5;
            vec3 ray=q+uv.x*e.rightWidth.xyz*e.rightWidth.w+uv.y*e.upHeight.xyz*e.upHeight.w;
            float axial=largestComponent(ray);
            float d=cubeOcclusion(e,ray,limit);
            float plane=dot(normal,q)/min(-.0001,dot(normal,ray));
            if(d+bias<axial*min(plane,1.)) {
                total+=dist*d/axial;
                count+=1.;
            }
        }
        float blocker=count>0.?total/count:dist;
        float ratio=min(3.,max(0.,dist-blocker)/max(blocker,localNear));
        u=e.rightWidth.xyz*max(unit,ratio*e.rightWidth.w);
        v=e.upHeight.xyz*max(unit,ratio*e.upHeight.w);
    }
    int taps=area?32:8;
    float hits=0.;
    for(int i=0;i<taps;++i) {
        float f=(float(i)+.5)/float(taps);
        vec2 offset=area?vec2(2.*f-1.,2.*fract(float(i)*.618034+.25)-1.):
                          sqrt(f)*vec2(cos(float(i)*2.39996),sin(float(i)*2.39996));
        vec3 ray=q+u*offset.x+v*offset.y;
        float plane=dot(normal,q)/min(-.0001,dot(normal,ray));
        float receiver=largestComponent(ray)*clamp(plane,0.,1.);
        hits+=step(receiver-bias,cubeOcclusion(e,ray,limit));
    }
    return hits/float(taps);
}
#endif

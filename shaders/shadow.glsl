layout(binding=11) uniform sampler2D splitDepth[4];
layout(location=45) uniform mat4 splitVP[4];
layout(location=61) uniform vec4 splitEnd;
layout(location=62) uniform vec4 splitWidth;
layout(location=63) uniform vec4 viewDepth;
layout(location=64) uniform int cascadeSize;

float softShadow(sampler2D tex,int i,vec3 n){
    float slope=1.-abs(dot(n,sun));
    float pixel=splitWidth[i]/float(cascadeSize);
    vec3 q=(splitVP[i]*vec4(P+n*pixel*(.35+.72*slope),1.)).xyz*.5+.5;
    if(any(greaterThan(abs(q-.5),vec3(.499))))return 1.;
    q.z-=(.15+.7*slope)*pixel/899.9;
    // Search for blockers in light space. Angular radius of the sun is ~0.00465 radians.
    float blockers=0.,depth=0.;
    for(int k=0;k<8;++k){
        float a=float(k)*2.39996;
        vec2 d=vec2(cos(a),sin(a))*sqrt(float(k)+.5);
        float z=textureLod(tex,q.xy+d*(1.55/float(cascadeSize)),0.).r;
        if(z<q.z){depth+=z;blockers++;}
    }
    float separation=blockers>0.?max(0.,q.z-depth/blockers)*899.9:0.;
    float radius=clamp(.00465*separation/pixel,1.15,7.);
    float result=0.;
    for(int k=0;k<12;++k){
        float a=float(k)*2.39996;
        vec2 d=vec2(cos(a),sin(a))*sqrt((float(k)+.5)/12.);
        float z=textureLod(tex,q.xy+d*radius/float(cascadeSize),0.).r;
        result+=step(q.z,z);
    }
    return result/12.;
}
// Sampler array indices have to be dynamically uniform on OpenGL 4.5.
float splitSample(int i,vec3 n){
    if(i==0)return softShadow(splitDepth[0],0,n);
    if(i==1)return softShadow(splitDepth[1],1,n);
    if(i==2)return softShadow(splitDepth[2],2,n);
    return softShadow(splitDepth[3],3,n);
}
float visibility(vec3 n){
    if(cascadeSize>0){
        float depth=dot(viewDepth,vec4(P,1));
        if(depth>=splitEnd.w)return 1.;
        int i=depth<splitEnd.x?0:depth<splitEnd.y?1:depth<splitEnd.z?2:3;
        float v=splitSample(i,n);
        float blend=smoothstep(.90*splitEnd[i],splitEnd[i],depth);
        if(blend>0.)v=mix(v,i==3?1.:splitSample(i+1,n),blend);
        return v;
    }
    float size=float(textureSize(shadows,0).x);
    float slope=1.-abs(dot(n,sun));
    vec3 q=(lightVP*vec4(P+n*((.28+.58*slope)*100./size),1.)).xyz*.5+.5;
    float edge=max(abs(q.x-.5),abs(q.y-.5));
    if(edge>.495||q.z<0.||q.z>=1.)return 1.;
    float v=0.;
    float bias=(.07+.28*slope)/size;
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)
        v+=texture(shadows,vec3(q.xy+vec2(x,y)/size,q.z-bias));
    return mix(v/9.,1.,smoothstep(.42,.495,edge));
}

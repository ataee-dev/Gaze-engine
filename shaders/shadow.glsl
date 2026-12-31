layout(binding=11) uniform sampler2D splitDepth[4];
layout(location=45) uniform mat4 splitVP[4];
layout(location=61) uniform vec4 splitEnd;
layout(location=62) uniform vec4 splitWidth;
layout(location=63) uniform vec4 viewDepth;
layout(location=64) uniform int cascadeSize;

#ifdef GAZE_PCSS
layout(location=342) uniform ivec2 shadowMode;
layout(location=343) uniform vec3 disk; // angular radius and two bias scales
vec3 cascadeColor(float v) {
    float depth=dot(viewDepth,vec4(P,1));
    vec3 colors[5]=vec3[5](vec3(.11,.65,1.),vec3(.24,1.,.32),vec3(1.,.5,.04),vec3(.7,.19,1.),vec3(.27));
    int i=depth<splitEnd.x?0:depth<splitEnd.y?1:depth<splitEnd.z?2:3;
    return mix(colors[i],colors[i+1],smoothstep(.90*splitEnd[i],splitEnd[i],depth))*(.15+.85*v);
}
vec2 diskTap(int k,int count) {
    float theta=2.39996323*float(k);
    return vec2(cos(theta),sin(theta))*sqrt((float(k)+.5)/float(count));
}
// Compare the four neighbours first, then interpolate visibility. The plane
// derivative predicts depth at each individual texel, even on steep slopes.
float planePCF(sampler2D tex,vec3 p,vec2 dz,vec2 d) {
    vec2 uv=p.xy+d/float(cascadeSize);
    vec2 f=fract(uv*float(cascadeSize)-.5);
    float z=p.z+dot(d-f,dz);
    vec4 receiver=z+vec4(dz.y,dz.x+dz.y,dz.x,0.);
    vec4 lit=step(receiver,textureGather(tex,uv,0));
    return mix(mix(lit.w,lit.z,f.x),mix(lit.x,lit.y,f.x),f.y);
}
float contactShadow(sampler2D tex,int i,vec3 normal) {
    float pixel=splitWidth[i]/float(cascadeSize);
    vec3 n=dot(normal,sun)<0.?-normal:normal;
    float slope=sqrt(max(0.,1.-pow(clamp(dot(n,sun),0.,1.),2.)));
    vec3 projN=mat3(splitVP[i])*n*vec3(splitWidth[i],splitWidth[i],899.9);
    vec2 dz=-projN.xy*sign(projN.z)/max(.3,abs(projN.z))*(pixel/899.9);
    vec3 p=(splitVP[i]*vec4(P+n*disk.y*slope*pixel,1.)).xyz*.5+.5;
    p.z-=disk.z*pixel/899.9;
    if(any(greaterThan(abs(p-.5),vec3(.499))))return 1.;
    if(shadowMode.x==1) {
        vec2 d=.5-fract(p.xy*float(cascadeSize));
        return step(p.z+dot(d,dz),textureLod(tex,p.xy,0.).x);
    }
    // With an orthographic directional light the change in footprint is
    // tan(angular radius) times the receiver-to-blocker separation in metres.
    float scale=tan(disk.x)/pixel;
    float search=clamp(24.*scale,2.,18.);
    float mass=0.,gap=0.;
    ivec2 size=textureSize(tex,0);
    for(int k=0;k<16;k++) {
        ivec2 cell=clamp(ivec2(p.xy*vec2(size)+diskTap(k,16)*search),ivec2(0),size-1);
        vec2 d=vec2(cell)+.5-p.xy*vec2(size);
        float diff=(p.z+dot(d,dz)-texelFetch(tex,cell,0).r)*899.9;
        if(diff>0.){gap+=diff;mass+=1.;}
    }
    if(mass==0.)return planePCF(tex,p,dz,vec2(0));
    float radius=clamp(scale*gap/mass,.45,15.);
    float sum=0.;
    for(int j=0;j<24;++j)sum+=planePCF(tex,p,dz,diskTap(j,24)*radius);
    return sum/24.;
}
#endif
float softShadow(sampler2D tex,int i,vec3 n){
#ifdef GAZE_PCSS
    if(shadowMode.x!=0)return contactShadow(tex,i,n);
#endif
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

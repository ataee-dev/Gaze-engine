layout(location=105) uniform vec3 environmentScale; // sun, sky, atmosphere
#ifdef GAZE_EMITTERS
vec3 evalEmitter(Emitter e,vec3 pos,vec3 base,float metal,float rough,vec3 n,vec3 v) {
    int type=int(e.powerType.w);
    vec3 power=e.powerType.rgb;
    if(type==0) {
        vec3 l=-e.axisOuter.xyz;
        float nl=dot(n,l);
        return facingLight(nl,l)?lighting(base,metal,rough,n,v,l,power*max(0.,nl),vec3(0),vec3(0),power):vec3(0);
    }
    vec3 d=e.positionRange.xyz-pos;
    float range=e.positionRange.w;
    float r2=dot(d,d);
    if(range>0.) {
        if(r2>=range*range)return vec3(0);
        float q=r2/(range*range);
        power*=1.-q*q;
    }
    if(type==3) {
        // Midpoint quadrature over solid angle. Integrate the BRDF at each
        // direction so highlights follow the shape and orientation of the source.
        float facing=dot(-d,e.axisOuter.xyz);
        if(facing<=0.)return vec3(0);
#ifdef GAZE_LOCAL_SHADOWS
        power*=emitterVisibility(e,pos,n);
#endif
        int count=lightConfig.y;
        vec3 sum=vec3(0);
#ifdef GAZE_FABRIC
        vec3 previousBody=scattered.rgb;
#endif
        for(int j=0;j<count;++j) for(int i=0;i<count;++i) {
            vec2 uv=2.*(vec2(i,j)+.5)/float(count)-1.;
            vec3 delta=d+uv.x*e.rightWidth.xyz*e.rightWidth.w+uv.y*e.upHeight.xyz*e.upHeight.w;
            float inv=inversesqrt(max(dot(delta,delta),1.e-8));
            vec3 l=delta*inv;
            float nl=dot(n,l);
            if(facingLight(nl,l))sum+=lighting(base,metal,rough,n,v,l,power*(max(0.,nl)*facing*inv*inv*inv),
                                                vec3(0),vec3(0),power*(facing*inv*inv*inv));
        }
        float area=4.*e.rightWidth.w*e.upHeight.w/float(count*count);
#ifdef GAZE_FABRIC
        scattered.rgb=previousBody+(scattered.rgb-previousBody)*area;
#endif
        return sum*area;
    }
    float d2=max(r2,.0001);
    vec3 l=d*inversesqrt(d2);
    float nl=dot(n,l);
    if(!facingLight(nl,l))return vec3(0);
    if(type==2) {
        float s=clamp((dot(-l,e.axisOuter.xyz)-e.axisOuter.w)/max(1.e-7,e.params.x-e.axisOuter.w),0.,1.);
        power*=s*s;
    }
#ifdef GAZE_LOCAL_SHADOWS
    if(!any(greaterThan(power,vec3(0))))return vec3(0);
    power*=emitterVisibility(e,pos,n);
#endif
    float cdValue=luminousIntensity(e,-l);
    vec3 li=power*(max(0.,nl)*cdValue/(d2+e.params.z));
    return lighting(base,metal,rough,n,v,l,li,vec3(0),vec3(0),power*(cdValue/(d2+e.params.z)));
}
layout(std430,binding=3) readonly buffer Assignments { uint lightIndices[]; };
layout(location=109) uniform ivec4 clusterGrid;
ivec2 clusterBounds() {
    if(clusterGrid.x==0)return ivec2(0,lightConfig.x);
    ivec2 tile=ivec2(gl_FragCoord.xy)/64;
    float z=1./gl_FragCoord.w;
    float depth=log(max(.09,z)/.09)/log(1400./.09);
    int layer=clamp(int(depth*float(clusterGrid.z)),0,clusterGrid.z-1);
    int cell=(layer*clusterGrid.y+tile.y)*clusterGrid.x+tile.x;
    return ivec2(lightIndices[cell],lightIndices[cell+1]);
}
vec3 directLighting(vec3 pos,vec3 base,float metal,float rough,vec3 n,vec3 v) {
    vec3 sum=vec3(0);
    ivec2 range=clusterBounds();
    for(int k=range.x;k<range.y;++k) {
        int i=clusterGrid.x==0?k:int(lightIndices[k]);
        sum+=evalEmitter(emitters[i],pos,base,metal,rough,n,v);
    }
    return sum;
}
vec3 occupancy(vec3 c) {
    if(clusterGrid.w==0)return c;
    ivec2 range=clusterBounds();
    float t=clamp(log2(1.+float(range.y-range.x))/6.,0.,1.);
    vec3 heat=mix(vec3(.015,.05,.8),vec3(.08,.9,.28),smoothstep(.05,.6,t));
    heat=mix(heat,vec3(1.,.04,.01),smoothstep(.55,1.,t));
    float line=min(mod(gl_FragCoord.x,64.),mod(gl_FragCoord.y,64.));
    return line<1.?vec3(.85):heat*(.28+min(.7,dot(c,vec3(.333))));
}
#else
vec3 directLighting(vec3 pos,vec3 base,float metal,float rough,vec3 n,vec3 v) { return vec3(0); }
vec3 occupancy(vec3 colorIn) { return colorIn; }
#endif

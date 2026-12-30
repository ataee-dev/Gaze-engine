#ifdef GAZE_CONTACT
layout(location=0) uniform mat4 vp;
layout(binding=28) uniform sampler2D cameraDepth;
layout(location=344) uniform vec3 contactState; // distance in metres, taps, debug
layout(location=345) uniform mat4 inverseCamera;
float contactVisibility(vec3 normal) {
    if(pass!=0 || contactState.y<1. || dot(normal,sun)<=0.)return 1.;
    vec2 dims=vec2(textureSize(cameraDepth,0));
    float metresPerPixel=2.*length(eye-P)/(dims.y*max(1.,length(vec3(vp[0].y,vp[1].y,vp[2].y))));
    float bias=max(.0006,.55*metresPerPixel);
    float reach=contactState.x;
    if(bias*3.>reach)return 1.;
    float visibility=1.;
    int taps=int(contactState.y);
    // March towards the source from a biased receiver. Test the actual
    // texel centre against the world tangent plane to reject self-hits.
    for(int i=1;i<=taps;i++) {
        float s=float(i)/float(taps);
        float t=reach*(.32*s+.68*s*s);
        vec3 p=P+normal*bias+sun*t;
        vec4 clip=vp*vec4(p,1.);
        if(clip.w<=.09)break;
        vec2 st=.5+.5*clip.xy/clip.w;
        vec2 edge=min(st,1.-st);
        if(min(edge.x,edge.y)<=0.)break;
        ivec2 at=ivec2(st*dims);
        float d=texelFetch(cameraDepth,at,0).r;
        float z=126./(1400.-1399.91*d);
        float gap=clip.w-z;
        float thick=max(.005,2.25*metresPerPixel)+.085*t;
        if(gap<bias*.35 || gap>=thick)continue;
        vec4 point=inverseCamera*vec4((vec2(at)+.5)*2./dims-1.,2.*d-1.,1.);
        float height=dot(normal,point.xyz/point.w-P);
        if(height<=bias)continue;
        float weight=smoothstep(bias,2.*bias,height)*(1.-smoothstep(.72,1.,s))*
                     (1.-smoothstep(.65*thick,thick,gap))*smoothstep(0.,.015,min(edge.x,edge.y));
        visibility=min(visibility,1.-weight);
        if(visibility<=.001)break;
    }
    return visibility;
}
#endif

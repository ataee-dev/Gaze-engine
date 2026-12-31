#ifdef GAZE_WATER_OPTICS
#if !defined(GAZE_CONTACT) && !defined(GAZE_TRANSMISSION)
layout(location=0) uniform mat4 vp;
#endif
layout(location=360) uniform vec4 waterPlane; // enable, elevation, IOR, wave amplitude
layout(location=361) uniform vec4 waterLoss;  // extinction per metre, contact foam
layout(location=362) uniform vec4 deepLight;  // in-scattered radiance, depth iterations
layout(location=363) uniform int waterDisplay;
#ifdef GAZE_DRIVE_VOLUME
#define mirroredDepth tracks
#elif defined(GAZE_TRANSMISSION)
#define mirroredDepth thicknessMask
#else
layout(binding=6) uniform sampler2D mirroredDepth;
#endif
#ifdef GAZE_WAVE_FIELD
in vec2 wavePosition;
vec3 waterIrradiance(vec3 point) {
    float depth=waterPlane.y-point.y;
    if(gridWave.x==0. || depth<=0.)return vec3(1.);
    float flux=1.;
    if(gridWave.z>0.) {
        // Interpolate focused energy between receiver slices. Below
        // the deepest slice scattering gradually erases the pattern.
        float s=clamp(2.*depth,0.,8.);
        vec4 a=waveCell(point.xz,2),b=waveCell(point.xz,3);
        int k=int(floor(s));
        float low=k==0?1.:k<=4?a[k-1]:b[k-5];
        float high=k<4?a[k]:b[min(3,k-4)];
        flux=mix(mix(low,high,fract(s)),1.,smoothstep(4.,8.,depth));
    }
    return flux*exp(-waterLoss.xyz*depth);
}
#endif
float dielectricWater(float eta,float m,out float cosine) {
    float ct2=1.-eta*eta*(1.-m*m);
    cosine=sqrt(max(0.,ct2));
    if(ct2<=0.)return 1.;
    float rs=(eta*m-cosine)/max(.000001,eta*m+cosine);
    float rp=(m-eta*cosine)/max(.000001,m+eta*cosine);
    return .5*(rs*rs+rp*rp);
}
vec3 pathWater(vec3 L,float d) {
    vec3 tr=exp(-waterLoss.xyz*min(max(d,0.),120.));
    return mix(deepLight.rgb,L,tr);
}
vec3 interfaceLight(vec3 V,vec3 up,float distanceToEye,vec3 foamLight) {
    vec2 screen=gl_FragCoord.xy/resolution;
    bool below=waterPlane.x<0.;
    vec3 n=below?-up:up;
    float mu=clamp(dot(n,V),0.,1.);
    float eta=below?waterPlane.z:1./waterPlane.z,ct;
    float reflectance=dielectricWater(eta,mu,ct);
    // At a waterline crossing the surface may be closer than the near
    // plane. Its clamped depth no longer encodes the true ray length.
    float z=max(.00001,1./gl_FragCoord.w);
    float b=linearDepth(textureLod(opaqueDepth,screen,0.).x);
    float contact=max(0.,b-z)*distanceToEye/max(.001,z);
    vec3 trDir=refract(-V,n,eta);
    vec2 hit=screen;
    float path=contact;
    float confidence=0.;
    if(reflectance<1.) {
        vec4 start=vp*vec4(P,1.),stepClip=vp*vec4(trDir,0.);
        float dz=max(.05,stepClip.w);
        float extent=clamp((b-z)/dz,0.,120.);
        // Solve for the exit at the depth of the displaced receiver. Keep
        // the unrefracted sample if a foreground occluder blocks the query.
        for(int i=0;i<int(deepLight.w);i++) {
            vec4 q=start+stepClip*extent;
            vec2 uv=q.xy/max(.0001,q.w)*.5+.5;
            if(q.w<=0. || any(greaterThan(abs(uv-.5),vec2(.5)))){confidence=0.;break;}
            float receiver=linearDepth(textureLod(opaqueDepth,uv,0.).x);
            if(receiver<=z+.0001){confidence=0.;break;}
            hit=uv;
            path=clamp((receiver-z)/dz,0.,120.);
            confidence=smoothstep(.001,.12,receiver-z);
            if(abs(path-extent)<.015)break;
            extent=mix(extent,path,.65);
        }
    }
    vec2 edge=min(hit,1.-hit);
    confidence*=smoothstep(.001,.064,min(edge.x,edge.y));
    // Blend radiance, not UVs: interpolating through another object at the
    // viewport boundary would drag that object's silhouette into the water.
    vec3 through=textureLod(opaqueColor,hit,0.).rgb;
    vec3 straight=textureLod(opaqueColor,screen,0.).rgb;
    if(!below) {
        through=pathWater(through,path);
        straight=pathWater(straight,contact);
    }
    through=mix(straight,through,confidence);
    path=mix(contact,path,confidence);
    // Compare the true reflected direction with that of the mean plane.
    vec3 planeNormal=vec3(0,below?-1.:1.,0);
    vec3 change=reflect(-V,n)-reflect(-V,planeNormal);
    vec4 delta=vp*vec4(change.x,-change.y,change.z,0.);
    vec2 reflected=clamp(screen+.19*delta.xy*smoothstep(.0,.11,abs(V.y)),vec2(.001),vec2(.999));
    vec3 reflectedLight=textureLod(reflection,reflected,0.).rgb;
    if(below) {
        float rear=linearDepth(textureLod(mirroredDepth,reflected,0.).x);
        reflectedLight=pathWater(reflectedLight,max(0.,rear-z)*distanceToEye/z);
    }
    // A band on solid intersections breaks into moving bubbles.
    float foam=0.;
    if(!below && waterLoss.w>0. && contact<.65) {
        float depth=contact*max(.16,abs(V.y));
        float patchNoise=noise(4.5*P.xz+time*vec2(.07,-.12));
        float detail=noise(52.*P.xz+up.xz+time*.41);
        float wet=1.-smoothstep(.007,.046+patchNoise*.16,depth);
        foam=wet*smoothstep(.24,.91,detail+.55*wet+.25*patchNoise-.24);
    }
#ifdef GAZE_WAVE_FIELD
    if(gridWave.x>0. && !below && waterLoss.w>0.) {
        float compression=waveCell(wavePosition,0).w;
        float bubbles=noise(12.*wavePosition+up.xz*1.6+time*.15);
        foam=max(foam,compression*smoothstep(.1,.77,bubbles+.22*compression));
    }
#endif
    if(waterDisplay==1)return vec3(reflectance);
    if(waterDisplay==2)return vec3(1.-exp(-.38*path));
    if(waterDisplay==3)return vec3(foam);
    return mix(mix(through,reflectedLight,reflectance),foamLight,foam);
}
#endif

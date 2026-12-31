#ifdef GAZE_DISPLAY
layout(binding=6) uniform sampler2D logLuminance;
layout(binding=7) uniform sampler2D meter;
layout(binding=8) uniform sampler3D grading;
layout(binding=0,rgba16) writeonly uniform image2D hdrOutput;
layout(location=13) uniform vec4 outputSettings; // enabled, local strength, LUT edge, HDR peak
layout(location=14) uniform float diffuseWhite;
float localGain(float reference) {
    if(outputSettings.y==0.)return 0.;
    vec2 grid=vec2(textureSize(logLuminance,0));
    vec2 p=gl_FragCoord.xy/(grid*16.);
    float centre=texture(logLuminance,p).r;
    float moment=0.,mass=0.;
    for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++) {
        vec2 d=vec2(i,j);
        float tile=texture(logLuminance,p+d/grid).r;
        float w=exp2(-.34*dot(d,d)-.12*pow(abs(tile-centre),2.));
        moment+=w*tile;mass+=w;
    }
    return outputSettings.y*clamp(reference-moment/mass,-4.,4.);
}
vec3 srgb(vec3 x) {
    return mix(12.92*x,1.055*pow(x,vec3(1./2.4))-.055,greaterThan(x,vec3(.0031308)));
}
vec3 pq(vec3 nits) {
    const float m1=2610./16384.,m2=2523./32.;
    vec3 u=pow(clamp(nits*.0001,0.,1.),vec3(m1));
    return pow((.8359375+18.8515625*u)/(1.+18.6875*u),vec3(m2));
}
void writeHDR(vec3 code) {
    if(outputSettings.w>0.)imageStore(hdrOutput,ivec2(gl_FragCoord.xy),vec4(code,1.));
}
vec3 calibrated(vec3 x) {
    vec3 ev=texelFetch(meter,ivec2(0),0).rgb;
    x=max(vec3(0.),x*exp2(ev.x+localGain(ev.z)));
    if(outputSettings.z>1.) {
        // A bounded shaper preserves highlights well beyond diffuse white.
        float n=outputSettings.z;
        vec3 s=texture(grading,(x/(1.+x)*(n-1.)+.5)/n).rgb;
        x=s/max(vec3(.00001),1.-s);
    }
    // A luminance shoulder maps 18% scene grey to 18% display white.
    float y=dot(x,vec3(.2126,.7152,.0722));
    vec3 sdr=x/(.82+y);
    sdr=clamp((sdr-.18)*controls.z+.18,0.,1.)*(1.-lens.w);
    if(outputSettings.w>0.) {
        float peak=outputSettings.w;
        vec3 wide=mat3(.627404,.069097,.0163916,
                       .329283,.919540,.0880132,
                       .043313,.011363,.8955952)*x;
        vec3 nits=wide*diffuseWhite/(1.+(y-.18)*diffuseWhite/peak);
        nits=(nits-.18*diffuseWhite)*controls.z+.18*diffuseWhite;
        writeHDR(pq(clamp(nits,0.,peak)*(1.-lens.w)));
    }
    return srgb(sdr);
}
#endif

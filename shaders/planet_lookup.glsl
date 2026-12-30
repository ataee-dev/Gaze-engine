#ifdef GAZE_PLANET
// One array keeps the LUT set within the OpenGL fragment sampler budget.
// 0 transmittance, 1 multiple scattering, 2 sky, 3 irradiance / pi,
// 4..19 pairs of aerial in-scattering and beam transmission.
layout(binding=31) uniform sampler2DArray planetLUT;
layout(location=350) uniform vec3 planetState; // enabled, camera altitude (km), irradiance
const float earthR=6360., topR=6460.;
vec3 tableValue(int layer,vec2 uv,vec2 size) {
    vec2 p=.5+clamp(uv,vec2(0),vec2(1))*(size-1.);
    return textureLod(planetLUT,vec3(p/vec2(192,96),float(layer)),0.).rgb;
}
vec2 densityUV(float h,float mu) {
    return vec2((mu+.25)*.8,sqrt(clamp(h*.01,0.,1.)));
}
bool earthHit(float h,float mu) {
    return mu<0. && (earthR+h)*(earthR+h)*mu*mu>h*(2.*earthR+h);
}
vec3 beamTr(float h,float mu) {
    if(earthHit(h,mu))return vec3(0);
    return tableValue(0,densityUV(h,mu),vec2(192,96));
}
// Symmetry around the plane of the sun permits azimuth in [0,pi].
// Warp elevation to preserve near-horizon detail.
vec2 skyCoords(vec3 d,vec3 s) {
    float x=dot(d.xz,s.xz)/max(1.e-7,length(d.xz)*length(s.xz));
    return vec2(acos(clamp(x,-1.,1.))*.318309886,.5+.5*sign(d.y)*sqrt(abs(d.y)));
}
vec3 skyRadiance(vec3 d,vec3 s) {
    return tableValue(2,skyCoords(d,s),vec2(192,96));
}
vec3 diffuseSky(vec3 n,vec3 s) {
    return tableValue(3,skyCoords(n,s),vec2(32,16));
}
vec3 skySource(vec3 sun) { return sun.y<-.12?-sun:sun; }
vec3 atmosphereReflection(vec3 d,vec3 s,float rough) {
    return mix(skyRadiance(d,s),diffuseSky(d,s),rough*rough);
}
vec3 aerialLayer(int offset,int slice,vec2 uv) {
    if(slice<=0)return vec3(float(offset));
    return tableValue(4+2*(slice-1)+offset,uv,vec2(96,48));
}
vec3 aerial(float distanceM,vec3 d,vec3 s,out vec3 tr) {
    float t=8.*sqrt(clamp(distanceM/1400.,0.,1.));
    int a=min(7,int(t));
    float f=(t*t-float(a*a))/float(2*a+1);
    vec2 uv=skyCoords(d,s);
    tr=mix(aerialLayer(1,a,uv),aerialLayer(1,a+1,uv),f);
    return mix(aerialLayer(0,a,uv),aerialLayer(0,a+1,uv),f);
}
#endif

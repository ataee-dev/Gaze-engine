#version 450 core
#define GAZE_PLANET
#include "planet_lookup.glsl"
layout(location=0) uniform int layer;
layout(location=1) uniform vec2 tableSize;
layout(location=2) uniform float sunY;
layout(location=0) out vec4 result;
const vec3 betaR=vec3(.005802,.013558,.0331);
const float betaM=.003996,extM=.00444;
const vec3 ozone=vec3(.000650,.001881,.000085);
const vec3 ground=vec3(.16,.155,.135);
const float invPi=.318309886;
vec3 medium(float h,out vec3 ray,out float mie) {
    h=max(0.,h);
    ray=betaR*exp(-h/8.);
    float d=exp(-h/1.2);
    mie=betaM*d;
    return ray+extM*d+ozone*max(0.,1.-abs(h-25.)/15.);
}
float boundary(float h,float mu) {
    float b=(earthR+h)*mu;
    if(earthHit(h,mu))return -b-sqrt(max(0.,b*b-h*(2.*earthR+h)));
    return -b+sqrt(max(0.,b*b+(100.-h)*(topR+earthR+h)));
}
vec3 direction(vec2 uv) {
    float a=3.14159265*uv.x,y=uv.y*2.-1.;
    y*=abs(y);
    float r=sqrt(max(0.,1.-y*y));
    return vec3(r*cos(a),y,r*sin(a));
}
vec3 zenith(float mu){return vec3(sqrt(max(0.,1.-mu*mu)),mu,0.);}
vec3 integrateBeam(float h,float mu) {
    if(earthHit(h,mu))return vec3(0);
    vec3 dir=zenith(mu),tau=vec3(0),r;
    float m,stepKm=boundary(h,mu)/64.;
    for(int i=0;i<64;i++) {
        vec3 p=vec3(0,earthR+h,0)+dir*((float(i)+.5)*stepKm);
        tau+=medium(length(p)-earthR,r,m)*stepKm;
    }
    return exp(-tau);
}
// For the first angular moment use isotropic phase and integrate the
// fraction that would be scattered from a unit isotropic incident field.
vec3 integrate(float h,vec3 d,vec3 s,float limit,int steps,bool moment,out vec3 trans,out vec3 feedback) {
    float end=min(limit,boundary(h,d.y));
    vec3 origin=vec3(0,earthR+h,0);
    float mu=dot(d,s),g=.8;
    float rayPhase=moment?.25*invPi:.1875*invPi*(1.+mu*mu);
    float miePhase=moment?.25*invPi:.25*invPi*(1.-g*g)/pow(max(.0001,1.+g*g-2.*g*mu),1.5);
    trans=vec3(1);
    feedback=vec3(0);
    vec3 radiance=vec3(0);
    for(int j=0;j<steps;++j) {
        float a=float(j)/float(steps),b=float(j+1)/float(steps);
        // Smaller segments close to the observer reduce horizon integration error.
        float dt=end*(b*b-a*a);
        vec3 p=origin+d*(end*.5*(a*a+b*b));
        float r=length(p),height=max(0.,r-earthR),sunMu=dot(p,s)/r;
        vec3 ray;
        float mie;
        vec3 ext=medium(height,ray,mie);
        vec3 tr=exp(-ext*dt);
        vec3 weight=trans*(1.-tr)/max(ext,vec3(1.e-9));
        vec3 source=beamTr(height,sunMu)*(ray*rayPhase+mie*miePhase);
        if(!moment)source+=(ray+mie)*tableValue(1,densityUV(height,sunMu),vec2(32));
        radiance+=weight*source;
        feedback+=weight*(ray+mie);
        trans*=tr;
    }
    if(limit>2000. && earthHit(h,d.y)) {
        float sunMu=dot(normalize(origin+d*end),s);
        radiance+=trans*ground*invPi*max(0.,sunMu)*beamTr(.002,sunMu);
        if(!moment)radiance+=trans*ground*tableValue(1,densityUV(0.,sunMu),vec2(32));
    }
    return radiance;
}
vec3 sphereSample(int i,int n) {
    float y=(float(i)+.5)*2./float(n)-1.;
    float a=float(i)*2.39996323,r=sqrt(1.-y*y);
    return vec3(r*cos(a),y,r*sin(a));
}
void main() {
    vec2 uv=(gl_FragCoord.xy-.5)/(tableSize-1.);
    float h=uv.y*uv.y*100.,mu=uv.x*1.25-.25;
    if(layer==0) {
        result=vec4(integrateBeam(h,mu),1);
    } else if(layer==1) {
        vec3 sum=vec3(0),gain=vec3(0);
        for(int i=0;i<48;i++) {
            vec3 tr,contribution;
            sum+=integrate(max(h,.002),sphereSample(i,48),zenith(mu),3000.,20,true,tr,contribution);
            gain+=contribution;
        }
        // Sum the geometric series for successive isotropic scattering orders.
        result=vec4(sum/max(vec3(1.e-4),vec3(48)-gain),1);
    } else if(layer==3) {
        vec3 n=direction(uv),s=zenith(sunY),sum=vec3(0);
        for(int i=0;i<96;i++) {
            vec3 wi=sphereSample(i,96);
            sum+=skyRadiance(wi,s)*max(0.,dot(n,wi));
        }
        result=vec4(sum*(4./96.),1);
    } else {
        vec3 tr,feedback;
        float f=float((layer-4)/2+1)/8.;
        float dist=layer==2?3000.:1.4*f*f;
        vec3 L=integrate(planetState.y,direction(uv),zenith(sunY),dist,layer==2?48:8,false,tr,feedback);
        result=vec4(layer>3 && layer%2==1?tr:L*planetState.z,1);
    }
}

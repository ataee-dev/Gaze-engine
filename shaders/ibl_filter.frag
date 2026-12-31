#version 450 core
#ifdef GAZE_CUBE_INPUT
layout(binding=0) uniform samplerCube source;
#else
layout(binding=0) uniform sampler2D source;
#endif
layout(location=0) uniform int face;
layout(location=1) uniform float rough;
layout(location=2) uniform int samples;
in vec2 coord;
out vec4 color;
const float pi=3.14159265359;
vec3 normalOfFace(vec2 p) {
    if(face==0)return vec3(1,-p.y,-p.x);
    if(face==1)return vec3(-1,-p.y,p.x);
    if(face==2)return vec3(p.x,1,p.y);
    if(face==3)return vec3(p.x,-1,-p.y);
    if(face==4)return vec3(p.x,-p.y,1);
    return vec3(-p.x,-p.y,-1);
}
vec3 sky(vec3 d,float solidAngle) {
#ifdef GAZE_CUBE_INPUT
    float side=float(textureSize(source,0).x);
    float major=max(abs(d.x),max(abs(d.y),abs(d.z)));
    float omega=4.*major*major*major/(side*side);
    return textureLod(source,d,.5*log2(max(1.,solidAngle/omega))).rgb;
#else
    float longitude=dot(d.xz,d.xz)<1.e-10?0.:atan(d.x,-d.z);
    vec2 uv=vec2(.638+longitude/(2.*pi),.532-asin(clamp(d.y,-1.,1.))/pi);
    vec2 size=vec2(textureSize(source,0));
    float omega=2.*pi*pi*max(.001,length(d.xz))/(size.x*size.y);
    float lod=.5*log2(max(1.,solidAngle/omega));
    return textureLod(source,uv,lod).rgb*vec3(1.,.89,.8)*.16;
#endif
}
void main() {
    vec3 n=normalize(normalOfFace(coord*2.-1.));
    if(rough==0.){color=vec4(sky(n,0.),1);return;}
    vec3 t=normalize(cross(abs(n.y)>.999?vec3(0,0,1):vec3(0,1,0),n));
    vec3 b=cross(n,t);
    vec3 sum=vec3(0);
    float total=0.,a2=pow(abs(rough),4.);
    // The negative roughness mode integrates irradiance divided by pi.
    for(int i=0;i<samples;++i) {
        float u=(float(i)+.5)/float(samples);
        float angle=6.28318530718*float(bitfieldReverse(uint(i)))*2.3283064365386963e-10;
        vec3 axis=cos(angle)*t+sin(angle)*b;
        vec3 l;
        float pdf,weight;
        if(rough<0.) {
            l=sqrt(u)*axis+sqrt(1.-u)*n;
            weight=1.;
            pdf=sqrt(1.-u)/pi;
        } else {
            float nh=sqrt((1.-u)/(1.+(a2-1.)*u));
            vec3 h=sqrt(max(0.,1.-nh*nh))*axis+nh*n;
            l=reflect(-n,h);
            weight=max(0.,dot(n,l));
            if(weight<=0.)continue;
            float denom=nh*nh*(a2-1.)+1.;
            pdf=.25*a2/(pi*denom*denom);
        }
        sum+=weight*sky(l,1./(float(samples)*max(pdf,1.e-8)));
        total+=weight;
    }
    color=vec4(sum/max(total,1.e-7),1);
}

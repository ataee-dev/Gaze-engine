#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 coord;
layout(location=3) in mat4 model;
layout(location=0) uniform mat4 vp;
layout(location=7) in vec4 colorFactor;
flat out vec4 paint;
out vec3 P,N;
#ifdef GAZE_TRANSMISSION
out float thicknessScale;
#endif
out vec2 uv,uv1;
layout(location=15) in vec2 coord1;
flat out float handedness;
layout(location=8) in vec4 meshTangent;
layout(location=9) in vec4 meshColor;
layout(location=14) in vec3 lightUV;
out vec3 chart;
#ifdef GAZE_COAT
out vec3 objectPoint;
#endif
out vec4 tangent;
out vec4 vertexColor;
layout(location=10) uniform float time;
layout(location=12) uniform int kind;
layout(location=18) uniform vec4 weather;
#ifdef GAZE_HIGHWAY
layout(location=19) uniform vec4 car;
layout(location=20) uniform vec4 heading;
#ifndef GAZE_DEPTH
layout(location=370) uniform vec3 previousCar;
layout(location=371) uniform vec3 previousAxis;
#endif
vec3 damaged(vec3 q,float damage,vec3 origin,vec3 axis) {
    if(damage < -1.5){
        float side=damage < -2.5 ? -1. : 1.;
        float crush=fract(-damage);
        vec3 right=normalize(cross(axis,vec3(0,1,0)))*side;
        vec3 delta=q-origin;
        float z=dot(delta,axis),x=dot(delta,right);
        float mask=smoothstep(.22,.96,x)*smoothstep(-1.6,.6,z);
        q-=crush*mask*(right*(.85+.22*sin(z*16.+q.y*26.))+axis*.34);
    }
    return q;
}
#endif
#ifdef GAZE_WATER_OPTICS
layout(location=360) uniform vec4 waterPlane;
#endif
void swell(vec2 d,float k,float a){
    float phase=k*dot(P.xz,d)-sqrt(9.81*k)*time;
    P.y+=a*sin(phase);
    N.xz-=a*k*d*cos(phase);
}
layout(location=10) in mat4 priorModel;
layout(location=100) uniform mat4 priorVP;
out vec4 oldClip;
#include "height_vertex.glsl"
#include "foliage.glsl"
#include "wave_grid.glsl"
#ifdef GAZE_WAVE_FIELD
out vec2 wavePosition;
layout(location=8) uniform vec3 eye;
#endif
void main(){
    vec3 localPosition=displace(position,normal,coord,mat3(model));
    uv1=coord1;
    handedness=sign(determinant(mat3(model)));
    chart=lightUV;
#ifdef GAZE_COAT
    objectPoint=localPosition;
#endif
    oldClip=priorVP*priorModel*vec4(localPosition,1);
    P=(model*vec4(localPosition,1)).xyz;
    N=normalize(transpose(inverse(mat3(model)))*normal);
#ifdef GAZE_TRANSMISSION
    thicknessScale=1./max(.000001,length(transpose(inverse(mat3(model)))*normal));
#endif
#ifdef GAZE_HIGHWAY
    P=damaged(P,colorFactor.w,car.xyz,heading.xyz);
#ifndef GAZE_DEPTH
    vec3 lastPoint=(priorModel*vec4(localPosition,1)).xyz;
    lastPoint=damaged(lastPoint,priorModel[0].w,previousCar,previousAxis);
    oldClip=priorVP*vec4(lastPoint,priorModel[3].w);
#endif
#endif
#ifndef GAZE_DEPTH
    if(kind==1){
        N=vec3(0,1,0);
        float wind=1.+1.45*weather.x+.35*weather.y;
#ifdef GAZE_WATER_OPTICS
        // The optical interface and its planar reflection share a waterline.
        // Small ripples perturb the shading normal in the fragment stage.
        if(waterPlane.x!=0.)wind=0.;
#endif
        swell(vec2(.8,.6),.42,.072*wind);
        swell(vec2(.96,-.28),.65,.042*wind);
        swell(vec2(.28,.96),.87,.024*wind);
    }
#endif
#ifdef GAZE_WAVE_FIELD
    wavePosition=P.xz;
    if(kind==1 && gridWave.x>0.) {
        // Taper only inside the immediate eye volume, so that a camera
        // crossing the mean waterline cannot be enveloped by a local crest.
        float fade=smoothstep(.03,.52,length(P-eye));
        vec3 previous=(priorModel*vec4(localPosition,1)).xyz;
        previous+=waveCell(previous.xz,int(gridWave.w)).xyz*fade;
        oldClip=priorVP*vec4(previous,1.);
        P+=fade*waveCell(wavePosition,0).xyz;
    }
#endif
    tangent=vec4(mat3(model)*meshTangent.xyz,meshTangent.w*sign(determinant(mat3(model))));
#ifdef GAZE_FOLIAGE
    bendPlant(P,N,tangent,oldClip,localPosition);
#endif
    vertexColor=meshColor;
#ifdef GAZE_HIGHWAY
    uv=coord;paint=colorFactor;if(paint.w < -1.5)paint.w=0.;
#else
    uv=coord;paint=colorFactor;
#endif
    gl_Position=vp*vec4(P,1);
}

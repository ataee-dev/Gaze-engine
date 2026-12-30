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
layout(location=10) in mat4 priorModel;
layout(location=100) uniform mat4 priorVP;
out vec4 oldClip;
#include "height_vertex.glsl"
#include "foliage.glsl"
#include "wave_grid.glsl"
#ifdef GAZE_WAVE_FIELD
out vec2 wavePosition;
layout(location=8) uniform vec3 eye;
layout(location=12) uniform int kind;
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
    uv=coord;paint=colorFactor;
    gl_Position=vp*vec4(P,1);
}

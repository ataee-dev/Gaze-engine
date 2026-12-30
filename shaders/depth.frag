#version 450 core
layout(binding=0) uniform sampler2D diffuse;
layout(location=15) uniform bool painted;
layout(location=29) uniform vec2 opacity;
in vec2 uv;
in vec4 vertexColor;
#include "views.glsl"
void main(){
    if(materialFlags.x==1 && reverseFace())discard;
    if(opacity.y>=0. && opacity.x*vertexColor.a*(painted?texture(diffuse,mapUV(0,uv)).a:1.)<opacity.y) discard;
}

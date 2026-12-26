#version 450 core
layout(binding=0) uniform sampler2D diffuse;
layout(location=15) uniform bool painted;
layout(location=29) uniform vec2 opacity;
in vec2 uv;
in vec4 vertexColor;
void main(){
    if(opacity.y>=0. && opacity.x*vertexColor.a*(painted?texture(diffuse,uv).a:1.)<opacity.y) discard;
}

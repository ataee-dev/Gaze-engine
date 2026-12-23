#version 450 core
layout(binding=0) uniform sampler2D diffuse;
layout(location=12) uniform int kind;
in vec2 uv;
void main(){
    if(kind==2 && texture(diffuse,uv).a<.32)discard;
}

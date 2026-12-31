#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec4 status;
layout(location=0) uniform mat4 vp;
flat out vec2 label;
void main(){
    label=status.zw;
    gl_Position=vp*vec4(position,1.);
}

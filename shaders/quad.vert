#version 450 core
out vec2 coord;
void main(){
    coord=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(coord*2.-1.,0.,1.);
}

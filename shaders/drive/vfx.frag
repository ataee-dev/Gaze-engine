#version 450 core
in vec2 st;
in vec4 tint;
flat in int kind;
out vec4 color;
void main(){
    float d=dot(st,st);
    float a=kind==0?max(0.,1.-abs(st.x))*(1.-st.y*st.y):exp(-d*(kind==2?3.7:2.9))*(1.-smoothstep(.7,1.,d));
    color=vec4(tint.rgb,tint.a*a);
}

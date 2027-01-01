#version 450 core
layout(binding=0) uniform sampler2D depthTex;
layout(location=17) uniform vec2 resolution;
in vec2 uv;
in vec4 paint;
in float eyeDepth;
flat in int kind;
out vec4 result;
void main(){
    float d=texture(depthTex,gl_FragCoord.xy/resolution).r;
    float z=.09*1400./(1400.-d*(1400.-.09));
    float fade=paint.a*smoothstep(-.002,.08,z-eyeDepth);
    float r=dot(uv,uv);
    float a=exp(-4.6*r)*(1.-smoothstep(.78,1.,r));
    if(kind==10)a=1.-smoothstep(.02,.24,abs(r-.67));
    if(kind==7) a*=.68+.21*sin(uv.x*9.+uv.y*3.)+.11*cos(uv.y*13.);
    a*=fade;
    result=vec4(paint.rgb*a,(kind==7||kind==9)?min(1.,a):0.);
}

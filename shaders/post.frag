#version 450 core
layout(binding=0) uniform sampler2D frame;
in vec2 coord;
out vec4 color;
vec3 tone(vec3 x){
    return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);
}
void main(){
    vec2 px=1./vec2(textureSize(frame,0));
    vec3 c=texture(frame,coord).rgb;
    vec3 glow=vec3(0);
    for(int i=0;i<16;i++){
        float r=float(i)+.5;
        vec2 stepUV=vec2(cos(2.4*r),sin(2.4*r))*r*px*1.25;
        glow+=max(texture(frame,coord+stepUV).rgb-.85,vec3(0));
    }
    c+=glow*.011;
    vec3 fuzzy=(texture(frame,coord+px*vec2(.54,.54)).rgb+
                texture(frame,coord+px*vec2(-.54,.54)).rgb+
                texture(frame,coord+px*vec2(.54,-.54)).rgb+
                texture(frame,coord-px*.54).rgb)*.25;
    c=mix(c,fuzzy,.29);
    c*=1.-.83*dot(coord-.5,coord-.5);
    c=tone(c*1.15);
    color=vec4(pow(c,vec3(1./2.2)),1.);
}

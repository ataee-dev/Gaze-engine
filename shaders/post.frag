#version 450 core
layout(binding=0) uniform sampler2D frame;
layout(binding=1) uniform sampler2D depthTex;
layout(location=0) uniform vec4 grade;
layout(location=1) uniform vec4 lens;
in vec2 coord;
out vec4 color;
vec3 tone(vec3 x){
    return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);
}
void main(){
    vec2 px=1./vec2(textureSize(frame,0));
    vec3 c=texture(frame,coord).rgb;
    if(coord.y<lens.z||coord.y>1.-lens.z){color=vec4(0,0,0,1);return;}
    if(lens.y>0.){
        float z=texture(depthTex,coord).r;
        float d=.09*1400./(1400.-z*(1400.-.09));
        float coc=clamp(abs(d-lens.x)/max(.1,d),0.,1.)*lens.y;
        for(int i=1;i<=16;i++){
            float a=float(i)*2.39996;
            c+=texture(frame,coord+px*vec2(cos(a),sin(a))*coc*sqrt(float(i)/16.)).rgb;
        }
        c/=17.;
    }
    vec3 glow=vec3(0);
    for(int i=0;i<16;i++){
        float r=float(i)+.5;
        vec2 stepUV=vec2(cos(2.4*r),sin(2.4*r))*r*px*1.25;
        glow+=max(texture(frame,coord+stepUV).rgb-.85,vec3(0));
    }
    c+=glow*.011*grade.w;
    vec3 fuzzy=(texture(frame,coord+px*vec2(.54,.54)).rgb+
                texture(frame,coord+px*vec2(-.54,.54)).rgb+
                texture(frame,coord+px*vec2(.54,-.54)).rgb+
                texture(frame,coord-px*.54).rgb)*.25;
    c=mix(c,fuzzy,.29);
    c*=1.-.83*dot(coord-.5,coord-.5);
    c*=exp2(grade.x)*vec3(1.+grade.z*.26,1.,1.-grade.z*.26);
    c=mix(vec3(dot(c,vec3(.2126,.7152,.0722))),c,grade.y);
    c=tone(max(vec3(0),c)*1.15)*(1.-lens.w);
    color=vec4(pow(c,vec3(1./2.2)),1.);
}

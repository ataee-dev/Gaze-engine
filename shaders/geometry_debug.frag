#version 450 core
layout(location=4) uniform int mode;
flat in vec2 label;
layout(location=0) out vec4 color;
layout(location=1) out vec4 geometry;
vec3 palette(uint id){
    uvec3 x=id*uvec3(747796405u,2891336453u,277803737u)+uvec3(7,29,53);
    x^=x>>16u;
    return .025+.73*vec3(x&255u)/255.;
}
void main(){
    vec3 rgb=palette(uint(label.y));
    if(mode==2)rgb=palette(uint(label.y)*521u+uint(gl_PrimitiveID));
    if(mode==3)rgb=label.x>2.5?vec3(.11,.82,.22):vec3(.04,.21,.76);
    if(mode==4)rgb=label.x>2.5?vec3(.1,.8,.24):label.x>1.5?vec3(1.,.04,.01):
        label.x>.5?vec3(.91,.51,.025):vec3(.065,.08,.105);
    color=vec4(rgb,1.);
    geometry=vec4(0.,1.,0.,1.);
}

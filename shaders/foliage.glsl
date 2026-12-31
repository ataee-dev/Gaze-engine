#ifdef GAZE_FOLIAGE
// Object-space height, scaled bend, current time, previous time.
layout(location=372) uniform vec4 canopy;
vec3 windOffset(vec3 p,mat4 pose,float t,out vec3 derivative) {
    vec3 root=pose[3].xyz;
    float height=max(canopy.x*length(pose[1].xyz),.00001);
    float h=clamp((p.y-root.y)/height,0.,1.);
    // Root-coherent gusts plus shorter waves towards branch tips. The
    // weighted absolute sum is <=1, including the small crosswind component.
    vec2 phase=vec2(dot(root.xz,vec2(.34,.17))-1.91*t,
                    dot(root.xz,vec2(-.37,.56))-3.17*t);
    float branch=dot(root.xz,vec2(1.7,-.8))+h*7.-5.31*t;
    vec2 gust=vec2(.66*sin(phase.x)+.11*sin(branch),.23*cos(phase.y));
    mat2 basis=mat2(.8,.6,-.6,.8);
    vec2 shift=basis*gust;
    vec2 slope=basis*vec2(.77*cos(branch),0.);
    slope=canopy.y*(2.*h*shift+h*h*slope);
    derivative=h<1.?vec3(slope.x,0.,slope.y):vec3(0.);
    return vec3(shift.x,0.,shift.y)*(canopy.y*height*h*h);
}
void bendPlant(inout vec3 p,inout vec3 n,inout vec4 frame,inout vec4 previous,vec3 local) {
    if(canopy.y<=0.)return;
    vec3 gradient;
    p+=windOffset(p,model,canopy.z,gradient);
    // The deformation is a height-dependent shear. Transform the tangent
    // by its Jacobian and the normal by its inverse transpose.
    frame.xyz+=gradient*frame.y;
    n=normalize(n-vec3(0.,dot(n,gradient),0.));
#ifndef GAZE_DEPTH
    vec4 old=priorModel*vec4(local,1.);
    old.xyz+=windOffset(old.xyz,priorModel,canopy.w,gradient);
    previous=priorVP*vec4(old.xyz,priorModel[3].w);
#endif
}
#endif

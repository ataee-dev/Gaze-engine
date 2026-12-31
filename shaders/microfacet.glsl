const float pi=3.14159265;
vec3 fresnel(vec3 f0,float vh){
    return f0+(1.-f0)*pow(clamp(1.-vh,0.,1.),5.);
}
// Height-correlated Smith visibility, including the 1/(4 N.L N.V) term.
float ggx(float nh,float nv,float nl,float rough){
    float a2=pow(rough,4.);
    float d=nh*nh*(a2-1.)+1.;
    float gv=nl*sqrt(nv*nv*(1.-a2)+a2);
    float gl=nv*sqrt(nl*nl*(1.-a2)+a2);
    return a2/(pi*d*d)*.5/max(.00001,gv+gl);
}

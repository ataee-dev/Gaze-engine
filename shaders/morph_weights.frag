#version 450 core
layout(binding=0) uniform sampler2D edges;
out vec4 weights;
float edge(ivec2 p,int axis) {
    if(any(lessThan(p,ivec2(0))) || any(greaterThanEqual(p,textureSize(edges,0))))return 0.;
    return texelFetch(edges,p,0)[axis];
}
// Estimate the two crossing positions and integrate the linear boundary
// across this pixel analytically, without precomputed area/search tables.
vec2 area(ivec2 p,int axis) {
    if(edge(p,axis)==0.)return vec2(0.);
    ivec2 normal=axis==0?ivec2(1,0):ivec2(0,1);
    ivec2 tangent=normal.yx;
    vec2 distanceToEnd=vec2(.5),crossing=vec2(0.);
    for(int side=0;side<2;side++) {
        ivec2 stepAlong=(2*side-1)*tangent;
        ivec2 q=p;
        for(int i=0;i<20;i++) {
            ivec2 beyond=q+stepAlong;
            ivec2 corner=q+side*tangent;
            float a=edge(corner,1-axis),b=edge(corner-normal,1-axis);
            if(edge(beyond,axis)==0. || a+b>0.) {
                crossing[side]=.5*(a-b);
                break;
            }
            q=beyond;
            distanceToEnd[side]+=1.;
        }
    }
    float inv=1./(distanceToEnd.x+distanceToEnd.y);
    float slope=(crossing.y-crossing.x)*inv;
    float mid=crossing.x+slope*distanceToEnd.x;
    float left=mid-.5*slope,right=mid+.5*slope;
    if(left*right<0.) {
        float base=.5/max(1.e-6,abs(slope));
        return base*vec2(pow(max(left,right),2.),pow(-min(left,right),2.));
    }
    return max(vec2(mid,-mid),vec2(0.));
}
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy);
    weights=vec4(area(p,0),area(p,1));
}

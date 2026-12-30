#version 450 core
layout(binding=0) uniform sampler2D previous;
layout(location=0) uniform ivec2 outputSize;
layout(location=1) uniform bool first;
out float nearestDepth;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy);
    if(first){
        float z=texelFetch(previous,p,0).r;
#ifdef GAZE_FARTHEST
        nearestDepth=z;
#else
        nearestDepth=126./(1400.-1399.91*z);
#endif
        return;
    }
    ivec2 size=textureSize(previous,0);
    // Overlap fractional footprints so an odd last row cannot disappear.
    ivec2 lo=p*size/outputSize,hi=((p+1)*size+outputSize-1)/outputSize;
#ifdef GAZE_FARTHEST
    nearestDepth=0.;
    for(int y=lo.y;y<hi.y;y++)for(int x=lo.x;x<hi.x;x++)
        nearestDepth=max(nearestDepth,texelFetch(previous,ivec2(x,y),0).r);
#else
    nearestDepth=1401.;
    for(int y=lo.y;y<hi.y;y++)for(int x=lo.x;x<hi.x;x++)
        nearestDepth=min(nearestDepth,texelFetch(previous,ivec2(x,y),0).r);
#endif
}

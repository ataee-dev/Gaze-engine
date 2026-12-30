vec3 positionAt(ivec2 pixel,ivec2 size){
    pixel=clamp(pixel,ivec2(0),size-1);
    float d=texelFetch(depthTex,pixel,0).r;
    float z=.09*1400./(1400.-d*(1400.-.09));
    return vec3((2.*(vec2(pixel)+.5)-vec2(size))*z/(focalLength*float(size.y)),-z);
}

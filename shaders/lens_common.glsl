layout(local_size_x=8,local_size_y=8) in;
layout(binding=0) uniform sampler2D scene;
layout(binding=1) uniform sampler2D field;
layout(binding=2) uniform sampler2D tiles;
layout(binding=0,rgba16f) writeonly uniform image2D result;
layout(location=0) uniform ivec3 params; // maximum sample count, tile search radius, diagnostic
vec4 envelope(ivec2 at) {
    vec4 best=texelFetch(tiles,at/16,0);
    for(int y=-params.y;y<=params.y;y++)for(int x=-params.y;x<=params.y;x++) {
        ivec2 tile=at/16+ivec2(x,y);
        if(any(lessThan(tile,ivec2(0))) || any(greaterThanEqual(tile,textureSize(tiles,0))))continue;
        vec4 next=texelFetch(tiles,tile,0);
        if(dot(next.xy,next.xy)>dot(best.xy,best.xy))best.xy=next.xy;
        best.zw=max(best.zw,next.zw);
    }
    return best;
}
void storeRGB(ivec2 at,vec3 rgb) {
    imageStore(result,at,vec4(rgb,1.));
}

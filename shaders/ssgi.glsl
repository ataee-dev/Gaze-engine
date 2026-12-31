layout(binding=4) uniform sampler2D shortRange;
layout(location=10) uniform bool screenGI;
// Joint bilateral reconstruction avoids blurring screen-space energy through
// depth discontinuities or across sharp changes of the receiving normal.
vec3 localBounce(vec3 base) {
    if(!screenGI)return base;
    ivec2 size=textureSize(depthTex,0),q=min(ivec2(coord*vec2(size)),size-1);
    if(texelFetch(depthTex,q,0).r>=1.)return base;
    vec3 n=texelFetch(geometry,q,0).xyz;
    float z=-positionAt(q,size).z;
    ivec2 low=textureSize(shortRange,0);
    vec2 p=coord*vec2(low)-.5;
    float weight=0.;
    vec3 sum=vec3(0);
    for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++) {
        ivec2 ij=clamp(ivec2(round(p))+ivec2(i,j),ivec2(0),low-1);
        vec4 sampleGI=texelFetch(shortRange,ij,0);
        vec3 normal=textureLod(geometry,(vec2(ij)+.5)/vec2(low),0.).xyz;
        vec2 d=p-vec2(ij);
        float w=exp(-.28*dot(d,d)-abs(z-sampleGI.a)*38./max(z,.1))*
                smoothstep(.7,.99,dot(n,normal));
        sum+=sampleGI.rgb*w;
        weight+=w;
    }
    return base+sum/max(weight,.001);
}

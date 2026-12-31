#ifdef GAZE_TILES
layout(std430,binding=0) buffer PageTable { uvec2 pages[]; };
layout(location=405) uniform ivec4 tileInfo; // source size, pool columns, tail, debug
layout(location=406) uniform ivec3 tileMode; // request, anisotropy, pinned only
layout(location=407) uniform int levelBase[15];
vec4 tileLookup(vec2 uv,int level,inout int missed){
    int l=level;
    if(tileMode.z!=0)l=max(l,tileInfo.z);
    for(;l<=tileInfo.z+7;l++){
        int w=tileInfo.x>>l;
        vec2 st=fract(uv)*float(w);
        ivec2 tile=ivec2(st)/128;
        int id=levelBase[l]+tile.y*max(1,w/128)+tile.x;
        if(l==level && tileMode.x!=0 && l<tileInfo.z)atomicOr(pages[id].y,1u);
        int slot=int(pages[id].x)-1;
        if(slot<0){missed=1;continue;}
        ivec2 cell=ivec2(slot%tileInfo.y,slot/tileInfo.y);
        // Interpolate in page-local space. Atlas dimensions and slot location
        // must never affect the rounding of the filter weights.
        vec2 local=st-vec2(tile*128)-.5;
        ivec2 at=cell*136+4+ivec2(floor(local));
        vec2 f=fract(local);
        vec4 a=mix(texelFetch(diffuse,at,0),texelFetch(diffuse,at+ivec2(1,0),0),f.x);
        vec4 b=mix(texelFetch(diffuse,at+ivec2(0,1),0),texelFetch(diffuse,at+ivec2(1,1),0),f.x);
        return mix(a,b,f.y);
    }
    return vec4(0.);
}
vec4 tiledColor(vec2 uv){
    vec2 dx=dFdx(uv)*float(tileInfo.x),dy=dFdy(uv)*float(tileInfo.x);
    float a=dot(dx,dx),b=dot(dx,dy),c=dot(dy,dy);
    float lambda=.5*(a+c+length(vec2(a-c,2.*b)));
    vec2 axis=abs(b)>1e-6?normalize(vec2(b,lambda-a)):(a>c?vec2(1,0):vec2(0,1));
    float major=sqrt(lambda),minor=max(1.,sqrt(max(0.,a+c-lambda)));
    int taps=clamp(int(ceil(major/minor)),1,tileMode.y);
    float lod=clamp(log2(max(minor,major/float(taps))),0.,float(tileInfo.z+7));
    vec2 direction=(axis.x*dx+axis.y*dy)/float(tileInfo.x);
    int missing=0;
    vec4 result=vec4(0.);
    for(int i=0;i<taps;i++){
        vec2 q=uv+direction*((float(i)+.5)/float(taps)-.5);
        vec4 lo=tileLookup(q,int(lod),missing);
        vec4 hi=tileLookup(q,int(ceil(lod)),missing);
        result+=mix(lo,hi,fract(lod));
    }
    if(tileInfo.w==1)return vec4(.51+.47*cos(lod*1.6+vec3(0,2,4)),1.);
    if(tileInfo.w==2)return missing!=0?vec4(1,.02,.01,1):vec4(.02,.85,.14,1);
    return result/float(taps);
}
#endif
vec4 baseSample(vec2 coord){
#ifdef GAZE_TILES
    if(tileInfo.x>0)return tiledColor(coord);
#endif
    return texture(diffuse,coord);
}

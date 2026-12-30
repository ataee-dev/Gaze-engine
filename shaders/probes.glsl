layout(location=107) uniform ivec3 gridSize;
layout(location=108) uniform vec4 volume;
layout(location=4) out vec4 bounceReceiver;
float probeDepth(int k,vec3 d) {
    vec3 a=abs(d);
    int ax=a.x>a.y?(a.x>a.z?0:2):(a.y>a.z?1:2);
    int face=ax*2+int(d[ax]<0.);
    vec2 st=vec2(d[(ax+1)%3],d[(ax+2)%3])/max(1.e-7,a[ax]);
    ivec2 ij=clamp(ivec2((st+1.)*4.),ivec2(0),ivec2(7));
    return probes[k].distanceField[(face*8+ij.y)*8+ij.x];
}
vec4 probeGI(vec3 p,vec3 n,vec3 reflected) {
    if(gridSize.x==0)return vec4(0,0,0,1);
    vec3 q=(p-volume.xyz)/volume.w;
    if(any(lessThan(q,vec3(-1)))||any(greaterThan(q,vec3(gridSize))))return vec4(0,0,0,1);
    q=clamp(q,vec3(0),vec3(gridSize-1));
    ivec3 lo=min(ivec3(q),gridSize-2);
    vec3 t=q-vec3(lo);
    float total=0.;
    vec4 sum=vec4(0);
    for(int i=0;i<8;i++) {
        ivec3 corner=ivec3(i&1,(i>>1)&1,i>>2);
        ivec3 cell=lo+corner;
        int k=(cell.z*gridSize.y+cell.y)*gridSize.x+cell.x;
        vec4 at=probes[k].position;
        if(at.w==0.)continue;
        vec3 d=p+n*volume.w*.025-at.xyz;
        float r=max(length(d),.0001);
        float side=dot(n,-d/r);
        if(side<=0.)continue;
        float depth=probeDepth(k,d);
        float visibility=1.-smoothstep(depth+.015*volume.w,depth+.12*volume.w,r);
        vec3 trilinear=mix(1.-t,t,vec3(corner));
        float w=visibility*trilinear.x*trilinear.y*trilinear.z*side;
        vec3 incoming=probeSample(k,n).rgb;
        float occ=probeSample(k,reflected).a;
        sum+=w*vec4(incoming,occ);
        total+=w;
    }
    return total>1.e-6?sum/total:vec4(0,0,0,1);
}

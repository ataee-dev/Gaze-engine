// The road profile supplies longitudinal UVs and a locally planar driving
// surface. The film changes the interface from asphalt to water (n=1.333).
layout(location=341) uniform bvec3 wetRoad; // hybrid, available mirror, coverage
float filmCoverage(vec3 point,float lane,float track,float grain,vec3 normal) {
    // Smooth basins in world metres. High-frequency grain moves the shore,
    // without breaking the water surface into independent mirror texels.
    float depression=.54*noise(point.xz*.61)+.31*noise(point.xz*1.43)+.15*grain;
    float flatness=smoothstep(.86,.99,normal.y);
    float water=clamp(wet,0.,1.);
    float height=depression+.56*water-1.065-.085*lane-.11*track;
    float aa=clamp(fwidth(height),.02,.11);
    return smoothstep(-aa,aa,height)*flatness*water;
}
vec3 roadRadiance(vec3 probe,vec3 n,vec3 normal,float pool,float rough,float ao,float dist,
                  out float weight) {
    weight=0.;
    if(!wetRoad.y || pool<=0. || pass!=0)return probe;
    vec3 up=normalize(cross(cross(heading.xyz,vec3(0,1,0)),heading.xyz));
    float planeError=abs(dot(up,P-car.xyz));
    float onPlane=1.-smoothstep(.10,.48,planeError);
    vec2 st=gl_FragCoord.xy/resolution+(n.xz-normal.xz)*vec2(.17,.28);
    vec2 edge=min(st,1.-st);
    weight=pool*onPlane*smoothstep(.005,.055,min(edge.x,edge.y))*
        (1.-smoothstep(20.,57.,dist))*(1.-smoothstep(.17,.52,rough));
    if(wetRoad.z || weight<=0.)return probe;
    // The projected angular footprint broadens with GGX alpha.
    vec2 footprint=.36*rough*rough*vec2(resolution.y/resolution.x,1.);
    vec3 sum=textureLod(opaqueColor,st,0.).rgb*2.;
    for(int i=0;i<12;++i) {
        float a=float(i)*2.39996323;
        vec2 disk=vec2(cos(a),sin(a))*sqrt((float(i)+.5)/12.);
        sum+=textureLod(opaqueColor,clamp(st+footprint*disk,0.,1.),0.).rgb;
    }
    return mix(probe,ao*sum/14.,weight);
}

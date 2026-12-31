layout(binding=7) uniform sampler2D opaqueColor;
layout(binding=15) uniform sampler2D opaqueDepth;
layout(location=44) uniform float turbidity;
layout(location=98) uniform bool refraction;
float linearDepth(float d){return .09*1400./(1400.-d*(1400.-.09));}
vec3 lakeScatter(vec3 base,vec2 wave,float distanceToEye){
    if(!refraction)return base;
    float front=linearDepth(gl_FragCoord.z);
    vec2 screen=gl_FragCoord.xy/resolution;
    float back=linearDepth(texture(opaqueDepth,screen).r);
    float path=max(0.,back-front)*distanceToEye/front;
    vec2 bend=screen+wave*vec2(.003,.011)*smoothstep(0.,1.4,path);
    if(linearDepth(texture(opaqueDepth,bend).r)<front)bend=screen;
    vec3 through=texture(opaqueColor,bend).rgb;
    vec3 transmission=exp(-vec3(.62,.24,.17)*turbidity*min(80.,path));
    float foam=(1.-smoothstep(.025,.34,path))*smoothstep(.05,.46,wave.x+wave.y);
    vec3 foamLight=vec3(.55,.65,.66);
#ifdef GAZE_PLANET
    if(planetState.x>0.)
        foamLight*=diffuseSky(vec3(0,1,0),skySource(solar.xyz))+sunRGB*max(0.,sun.y);
#endif
    return mix(base*(1.-transmission)+through*transmission,foamLight,foam*.54);
}

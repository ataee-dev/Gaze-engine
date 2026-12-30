#ifdef GAZE_WAVE_FIELD
layout(binding=7,rgba16f) readonly uniform image2DArray waveGrid;
layout(location=364) uniform vec4 gridWave; // resolution, period, solar focus, previous displacement layer
vec4 waveCell(vec2 position,int plane) {
    vec2 p=position*(gridWave.x/gridWave.y);
    ivec2 origin=ivec2(floor(p));
    int mask=int(gridWave.x)-1;
    vec2 f=fract(p);
    vec4 a=imageLoad(waveGrid,ivec3(origin&mask,plane));
    vec4 b=imageLoad(waveGrid,ivec3((origin+ivec2(1,0))&mask,plane));
    vec4 c=imageLoad(waveGrid,ivec3((origin+ivec2(0,1))&mask,plane));
    vec4 d=imageLoad(waveGrid,ivec3((origin+ivec2(1,1))&mask,plane));
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}
#endif

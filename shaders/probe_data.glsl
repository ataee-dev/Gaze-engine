struct Probe {
    vec4 position;
    vec4 lobes[6];
    float distanceField[384];
};
layout(std430,binding=5) readonly buffer IrradianceVolume { Probe probes[]; };
vec4 probeSample(int k,vec3 n) {
    return n.x*n.x*probes[k].lobes[n.x<0.?1:0]+n.y*n.y*probes[k].lobes[n.y<0.?3:2]+
           n.z*n.z*probes[k].lobes[n.z<0.?5:4];
}

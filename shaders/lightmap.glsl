in vec3 chart;
layout(location=106) uniform ivec3 bakedConfig; // chart size, direct, indirect
struct Irradiance { vec4 direct; vec4 indirect; };
layout(std430,binding=4) readonly buffer DiffuseMaps { Irradiance texels[]; };

vec3 bakedTexel(int index) {
    return texels[index].direct.rgb*float(bakedConfig.y)+texels[index].indirect.rgb*float(bakedConfig.z);
}
vec3 readLightmap(vec3 base) {
    int size=bakedConfig.x;
    vec2 p=clamp(chart.xy,0.,1.)*float(size-1);
    ivec2 ij=min(ivec2(p),ivec2(size-2));
    vec2 t=p-vec2(ij);
    int k=(int(round(chart.z))*size+ij.y)*size+ij.x;
    vec3 irradiance=mix(mix(bakedTexel(k),bakedTexel(k+1),t.x),
                        mix(bakedTexel(k+size),bakedTexel(k+size+1),t.x),t.y);
    return base*(1.-dielectric.rgb)*irradiance/pi;
}

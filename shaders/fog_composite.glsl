layout(binding=5) uniform sampler3D integratedFog;
layout(location=11) uniform int fogMode;
vec3 fogged(vec3 sceneColor,vec2 uv) {
    if(fogMode==0)return sceneColor;
    float d=texture(depthTex,uv).r;
    float depth=126./(1400.-1399.91*d);
    float z=clamp(log(depth/.09)/log(2000.),0.,1.);
    float n=float(textureSize(integratedFog,0).z);
    vec4 value=textureLod(integratedFog,vec3(uv,z-.5/n),0.);
    value=mix(vec4(0,0,0,1),value,min(1.,z*n));
    if(fogMode==2)return vec3(value.w);
    if(fogMode==3)return value.rgb;
    return sceneColor*value.w+value.rgb;
}

#ifdef GAZE_HEIGHT
layout(binding=26) uniform sampler2D heightTex;
layout(location=292) uniform vec4 relief; // depth, mode, view and shadow step caps
out float reliefWorld;
vec3 displace(vec3 p,vec3 n,vec2 tc,mat3 linear) {
    reliefWorld=relief.x/max(1.e-6,length(transpose(inverse(linear))*n));
    if(relief.y>2.5)p+=n*((textureLod(heightTex,tc,0.).r-1.)*relief.x);
    return p;
}
#else
vec3 displace(vec3 p,vec3 n,vec2 tc,mat3 linear) { return p; }
#endif

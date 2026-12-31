// Texture coordinates are selected independently of the image and sampler.
// The two rows contain rotation times scale, offset and the UV set index.
in vec2 uv1;
flat in float handedness;
layout(location=290) uniform ivec3 materialFlags; // faces, blend, unlit
bool reverseFace() { return gl_FrontFacing==(handedness<0.); }
vec2 parallaxUV(vec2 tc) {
#if defined(GAZE_HEIGHT) && !defined(GAZE_DEPTH)
    return tc+reliefShift;
#else
    return tc;
#endif
}
#ifdef GAZE_VIEWS
layout(location=264) uniform vec4 uvRows[26];
vec2 mapUV(int slot,vec2 tc) {
    vec4 x=uvRows[slot*2],y=uvRows[slot*2+1];
    vec2 p=x.w>0.?uv1:parallaxUV(tc);
    return vec2(dot(x.xy,p)+x.z,dot(y.xy,p)+y.z);
}
vec4 basisFor(int slot,vec4 frame) {
    // Reconstruct tangent derivatives when the normal map has another basis.
    vec4 x=uvRows[slot*2],y=uvRows[slot*2+1];
    return x.w!=0. || x.y!=0. || x.x<0. || y.y<0.?vec4(0):frame;
}
#else
vec2 mapUV(int slot,vec2 tc) {return parallaxUV(tc);}
vec4 basisFor(int slot,vec4 frame) {return frame;}
#endif

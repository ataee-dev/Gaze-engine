// Return just the fraction of scene radiance that leaves the sharp image.
// The knee has continuous slope. Bound very bright outliers in sensor space.
vec3 scatterSource(vec3 x,float exposure,float threshold) {
    float peak=max(x.r,max(x.g,x.b))*exposure;
    float knee=max(.00001,.5*threshold);
    float t=clamp(peak-threshold+knee,0.,2.*knee);
    float share=max(t*t/(4.*knee),peak-threshold);
    return max(vec3(0),x)*(share/(1.+share/64.))/max(.000001,peak);
}

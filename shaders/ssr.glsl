layout(binding=2) uniform sampler2D geometry;
layout(location=4) uniform mat3 normalToView;
layout(location=7) uniform int raySteps;
// View-space ray marching over the opaque HDR result. Invalid rays keep the environment.
vec3 reflectedScene(vec3 base){
    if(raySteps==0)return base;
    ivec2 size=textureSize(depthTex,0),pixel=min(ivec2(coord*vec2(size)),size-1);
    vec4 data=texelFetch(geometry,pixel,0);
    if(data.w>.55||dot(data.xyz,data.xyz)<.2||texelFetch(depthTex,pixel,0).r>=1.)return base;
    vec3 n=normalize(normalToView*data.xyz);
    vec3 p=positionAt(pixel,size);
    vec3 eyeRay=normalize(p);
    vec3 ray=reflect(eyeRay,n);
    float weight=(1.-smoothstep(.08,.55,data.w))*(.09+.65*pow(1.-abs(dot(n,eyeRay)),4.));
    float previous=0.,lastT=0.;
    vec2 projection=.5*quality.z*vec2(float(size.y)/float(size.x),1.);
    for(int i=1;i<=raySteps;i++){
        float t=.05*float(i)+.016*float(i*i);
        vec3 q=p+n*.04+ray*t;
        if(q.z>-.09)break;
        vec2 st=.5+projection*q.xy/(-q.z);
        vec2 edge=min(st,1.-st);
        if(min(edge.x,edge.y)<=0.)break;
        float delta=positionAt(ivec2(st*vec2(size)),size).z-q.z;
        if(previous<0. && delta>=0.){
            float lo=lastT,hi=t;
            for(int j=0;j<5;j++){
                float mid=.5*(lo+hi);
                vec3 point=p+n*.04+ray*mid;
                vec2 uv=.5+projection*point.xy/(-point.z);
                float error=positionAt(ivec2(uv*vec2(size)),size).z-point.z;
                if(error<0.)lo=mid;
                else {hi=mid;st=uv;delta=error;}
            }
            if(delta>.085+.014*hi)break;
            t=hi;edge=min(st,1.-st);
            float fade=smoothstep(.0,.09,min(edge.x,edge.y))*(1.-smoothstep(.7,1.,float(i)/float(raySteps)));
            vec2 tap=vec2(1.5*data.w*t)/vec2(size);
            vec3 hit=.5*textureLod(frame,st,0.).rgb+.25*(textureLod(frame,st+tap,0.).rgb+textureLod(frame,st-tap,0.).rgb);
            return mix(base,hit,weight*fade);
        }
        previous=delta;lastT=t;
    }
    return base;
}

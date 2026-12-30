#version 450 core
layout(location=0)uniform mat4 vp;
layout(location=4)uniform vec3 eye;
layout(location=5)uniform vec4 params;
layout(location=6)uniform ivec2 counts;
layout(location=7)uniform vec3 car;
layout(std430,binding=0) readonly buffer Effects{vec4 particles[];};
out vec2 st;
out vec4 tint;
flat out int kind;
float rand(float x){return fract(sin(x*13.171+4.4)*42731.151);}
void main(){
    st=vec2(gl_VertexID%2,gl_VertexID/2)*2.-1.;
    int id=gl_InstanceID;float i=float(id),t=params.x;
    float day=.14+.86*smoothstep(-.14,.11,params.y);
    vec3 p;
    float width,height;
    kind=0;
    if(id<counts.x+counts.y){
        bool snow=id>=counts.x;
        vec3 seed=vec3(rand(i+.43),rand(i+8.23),rand(i+.101));
        vec3 box=vec3(38.,16.,38.);
        vec3 wind=snow?vec3(1.7,-2.36,.42):vec3(3.5,-17.5,1.2);
        vec3 world=seed*box+wind*t;
        if(snow)world.xz+=.42*vec2(cos(t*.93+i),sin(t*1.35+i));
        p=eye+mod(world-eye,box)-box*.5;
        float alpha=smoothstep(.45,2.,length(p-eye))*(1.-smoothstep(14.,21.,length(p-eye)))*smoothstep(-.3,.14,p.y-car.y);
        width=snow?.012+.014*seed.y:.008;
        height=snow?width:.135+.09*seed.z;
        tint=vec4(vec3(.8,.89,1.)*day*1.68,alpha*(snow?.92:.22));
        kind=snow?1:0;
    }else{
        int k=(id-counts.x-counts.y)*2;
        vec4 a=particles[k],v=particles[k+1];
        p=a.xyz;kind=2;
#ifdef GAZE_CITY
        // A negative extent encodes a custom soft billboard with linear RGBA.
        if(a.w<0.){
            width=height=-a.w;
            tint=v;
            kind=3;
        }else{
            width=(v.w>1.5?.118:.07)+a.w*(v.w>1.5?.43:.69);
            height=width;
            tint=vec4(vec3(.66,.73,.76)*day,(1.-a.w)*(v.w>1.5?.094:.124+params.z*.3));
        }
#else
        width=(v.w>1.5?.118:.07)+a.w*(v.w>1.5?.43:.69);
        height=width;
        tint=vec4(vec3(.66,.73,.76)*day,(1.-a.w)*(v.w>1.5?.094:.124+params.z*.3));
#endif
    }
#ifdef GAZE_HIGHWAY
    if(kind==2 && particles[(id-counts.x-counts.y)*2+1].w>2.5){
        width=.032;height=.077;
        tint=vec4(18.,4.,.23,1.-particles[(id-counts.x-counts.y)*2].w);
    }
#endif
    vec3 dir=normalize(eye-p);
    vec3 right=normalize(cross(vec3(0,1,0),dir)),up=cross(dir,right);
    if(kind==0)up=normalize(vec3(-.2,1,-.068));
    gl_Position=vp*vec4(p+right*st.x*width+up*st.y*height,1.);
}

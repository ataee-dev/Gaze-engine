#version 450 core
layout(binding=0) uniform sampler2D frame;
layout(binding=1) uniform sampler2D depthTex;
layout(location=0) uniform vec4 grade;
layout(location=1) uniform vec4 lens;
layout(binding=3) uniform sampler2D indirectLight;
in vec2 coord;
out vec4 color;
layout(location=2) uniform vec4 controls; // strength, radius, contrast, vignette
layout(location=3) uniform vec3 quality;  // sample count, FXAA, focal length

float luma(vec3 x){
    float y=dot(x,vec3(.2126,.7152,.0722));
    return sqrt(y/(1.+y));
}
// Directional FXAA. Reject samples that introduce new extrema.
vec3 antialias(vec3 center,vec2 px){
    if(quality.y==0.)return center;
    float nw=luma(textureOffset(frame,coord,ivec2(-1,1)).rgb);
    float ne=luma(textureOffset(frame,coord,ivec2(1,1)).rgb);
    float sw=luma(textureOffset(frame,coord,ivec2(-1,-1)).rgb);
    float se=luma(textureOffset(frame,coord,ivec2(1,-1)).rgb);
    float m=luma(center);
    float low=min(m,min(min(nw,ne),min(sw,se)));
    float high=max(m,max(max(nw,ne),max(sw,se)));
    if(high-low<max(.035,high*.12))return center;
    vec2 dir=vec2(nw+ne-sw-se,sw+nw-se-ne);
    float bias=max((nw+ne+sw+se)*.03125,.0078);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+bias),-6.,6.)*px;
    vec3 a=.5*(texture(frame,coord-dir/6.).rgb+texture(frame,coord+dir/6.).rgb);
    vec3 b=.5*a+.25*(texture(frame,coord-dir*.5).rgb+texture(frame,coord+dir*.5).rgb);
    float y=luma(b);
    return y<low||y>high?a:b;
}
vec3 positionAt(ivec2 pixel,ivec2 size){
    pixel=clamp(pixel,ivec2(0),size-1);
    float d=texelFetch(depthTex,pixel,0).r;
    float z=.09*1400./(1400.-d*(1400.-.09));
    return vec3((2.*(vec2(pixel)+.5)-vec2(size))*z/(quality.z*float(size.y)),-z);
}
vec3 closer(vec3 a,vec3 b){return abs(a.z)<abs(b.z)?a:b;}
// Analytic integral of cos(theta - normalAngle) * sin(theta) in a view slice.
// Integrate the two half-slices separately to account for |sin(theta)|.
float arc(float theta,float angle){
    return .25*(cos(angle)-cos(2.*theta-angle)+2.*theta*sin(angle));
}
float horizonAO(ivec2 pixel,ivec2 size,vec3 p,vec3 n,float radius,float projected,int count){
    const float halfPi=1.57079633;
    vec3 v=normalize(-p);
    float visible=0.,full=0.;
    int slices=count>=24?4:count>=16?3:2;
    int steps=count>=16?4:3;
    for(int i=0;i<slices;i++){
        float phi=(float(i)+.25)*3.14159265/float(slices);
        vec2 axis=vec2(cos(phi),sin(phi));
        vec3 bitangent=normalize(cross(v,vec3(axis,0)));
        vec3 tangent=cross(bitangent,v);
        vec2 components=vec2(max(.0001,dot(n,v)),dot(n,tangent));
        float angle=atan(components.y,components.x);
        float len=length(components);
        for(int side=-1;side<=1;side+=2){
            float horizon=-1.;
            for(int j=1;j<=steps;j++){
                float s=float(j)/float(steps);
                float r=max(1.,projected*s*s);
                ivec2 at=pixel+ivec2(round(axis*(r*float(side))));
                if(any(lessThan(at,ivec2(0)))||any(greaterThanEqual(at,size)))break;
                vec3 delta=positionAt(at,size)-p;
                float d=length(delta);
                if(d<.0001||d>=radius)continue;
                // Bias the elevation to suppress self-occlusion on nearly flat surfaces.
                float h=dot(v,delta)/d-.045;
                horizon=max(horizon,mix(h,-1.,smoothstep(.2*radius,radius,d)));
            }
            float a=float(side)*angle;
            float limit=halfPi+a;
            visible+=len*arc(min(acos(clamp(horizon,-1.,1.)),limit),a);
            full+=len*arc(limit,a);
        }
    }
    return 1.-clamp(controls.x*(1.-visible/max(full,.001)),0.,.65);
}
float occlusion(){
    int count=int(quality.x);
    if(count==0||controls.x==0.)return 1.;
    ivec2 size=textureSize(depthTex,0),q=ivec2(gl_FragCoord.xy);
    vec3 p=positionAt(q,size);
    float radius=controls.y;
    float projected=min(64.,.5*quality.z*float(size.y)*radius/(-p.z));
    if(projected<1.5||-p.z>120.)return 1.;
    vec3 dx=closer(positionAt(q+ivec2(1,0),size)-p,p-positionAt(q-ivec2(1,0),size));
    vec3 dy=closer(positionAt(q+ivec2(0,1),size)-p,p-positionAt(q-ivec2(0,1),size));
    vec3 n=cross(dx,dy);
    if(dot(n,n)<1.e-16)return 1.;
    n=normalize(n);
    if(count>=10)return horizonAO(q,size,p,n,radius,projected,count);
    float sum=0.;
    for(int i=0;i<count;i++){
        float a=float(i)*2.399963;
        float r=1.+(projected-1.)*(float(i)+.5)/float(count);
        vec3 delta=positionAt(q+ivec2(round(vec2(cos(a),sin(a))*r)),size)-p;
        float d=length(delta);
        sum+=max(dot(n,delta)/max(d,.0001)-.10,0.)*(1.-smoothstep(.15*radius,radius,d));
    }
    return 1.-min(.46,2.4*controls.x*sum/float(count));
}
#include "ssr.glsl"
vec3 tone(vec3 x){
    return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);
}
void main(){
    vec2 px=1./vec2(textureSize(frame,0));
    vec3 c=texture(frame,coord).rgb;
    if(coord.y<lens.z||coord.y>1.-lens.z){color=vec4(0,0,0,1);return;}
    c=reflectedScene(antialias(c,px));
    if(quality.x>0.)c-=min(c,texture(indirectLight,coord).rgb)*(1.-occlusion());
    if(lens.y>0.){
        float z=texture(depthTex,coord).r;
        float d=.09*1400./(1400.-z*(1400.-.09));
        float coc=clamp(abs(d-lens.x)/max(.1,d),0.,1.)*lens.y;
        vec3 blurred=vec3(0);
        for(int i=1;i<=16;i++){
            float a=float(i)*2.39996;
            blurred+=texture(frame,coord+px*vec2(cos(a),sin(a))*coc*sqrt(float(i)/16.)).rgb;
        }
        c=mix(c,blurred/16.,smoothstep(.5,3.,coc));
    }
    vec3 glow=vec3(0);
    if(grade.w>0.)for(int i=0;i<16;i++){
        float r=float(i)+.5;
        vec2 stepUV=vec2(cos(2.4*r),sin(2.4*r))*r*px*1.25;
        glow+=max(texture(frame,coord+stepUV).rgb-.85,vec3(0));
    }
    c+=glow*.011*grade.w;
    c*=1.-controls.w*dot(coord-.5,coord-.5);
    c*=exp2(grade.x)*vec3(1.+grade.z*.26,1.,1.-grade.z*.26);
    c=mix(vec3(dot(c,vec3(.2126,.7152,.0722))),c,grade.y);
    c=tone(max(vec3(0),c)*1.15);
    c=clamp((c-.18)*controls.z+.18,0.,1.)*(1.-lens.w);
    color=vec4(pow(c,vec3(1./2.2)),1.);
}

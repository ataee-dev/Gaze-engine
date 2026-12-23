#version 450 core
layout(binding=0) uniform sampler2D diffuse;
layout(binding=1) uniform sampler2D normalTex;
layout(binding=3) uniform sampler2DShadow shadows;
layout(binding=4) uniform sampler2D reflection;
layout(location=4) uniform mat4 lightVP;
layout(location=8) uniform vec3 eye;
layout(location=9) uniform int pass;
layout(location=10) uniform float time;
layout(location=11) uniform vec2 resolution;
layout(location=12) uniform int kind;
layout(location=13) uniform vec3 tint;
layout(location=14) uniform float roughness;
layout(location=15) uniform bool painted;
layout(location=16) uniform bool bump;
in vec3 P,N;
flat in vec4 paint;
in vec2 uv;
out vec4 color;
const vec3 sun=normalize(vec3(-.72,.39,-.56));
float hash(vec2 p){
    vec3 p3=fract(p.xyx*.1031);p3+=dot(p3,p3.yzx+33.33);
    return fract((p3.x+p3.y)*p3.z);
}
float noise(vec2 p){
    vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float visibility(vec3 n){
    vec3 q=(lightVP*vec4(P+n*.032,1.)).xyz*.5+.5;
    float edge=max(abs(q.x-.5),abs(q.y-.5));
    if(edge>.495)return .88;
    float v=0.;
    vec2 stepSize=1./vec2(textureSize(shadows,0));
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)
        v+=texture(shadows,vec3(q.xy+stepSize*vec2(x,y),q.z-.00016));
    return mix(v/9.,.88,smoothstep(.42,.495,edge));
}
vec3 mappedNormal(vec3 n){
    vec3 a=dFdx(P),b=dFdy(P);
    vec2 t=dFdx(uv),s=dFdy(uv);
    vec3 i=cross(b,n),j=cross(n,a);
    vec3 T=i*t.x+j*s.x, B=i*t.y+j*s.y;
    float k=inversesqrt(max(1.e-16,max(dot(T,T),dot(B,B))));
    vec3 map=texture(normalTex,uv).xyz*2.-1.;
    return normalize(mat3(T*k,B*k,n)*map);
}
vec3 lake(vec3 V,float dist){
    vec2 p=P.xz;
    float damp=.8+.42*noise(p*.41);
    vec2 wave=vec2(0);
    for(int i=0;i<5;i++){
        float f=1.5*pow(2.06,float(i));
        vec2 st=p*vec2(.55,1.52)*f+time*vec2(.22,-.28)*sqrt(f);
        wave+=vec2(noise(st),noise(st+42.))-.5;
        p=mat2(.92,.39,-.39,.92)*p;
    }
    wave*=damp;
    vec2 q=gl_FragCoord.xy/resolution;
    q+=wave*vec2(.0038,.014)*min(1.4,22./dist);
    vec3 r=texture(reflection,q).rgb;
    float fresnel=pow(1.-clamp(V.y+wave.y*.034,0.,1.),4.);
    vec3 base=vec3(.008,.047,.048)*(.84+.23*wave.x);
    return mix(base,r*vec3(.83,.94,1.),.27+.68*fresnel);
}
void main(){
    if(pass==1&&P.y<0.)discard;
    vec3 V=normalize(eye-P);
    float dist=length(eye-P);
    if(kind==1){color=vec4(lake(V,dist)*paint.rgb,1);return;}
    vec4 texel=painted?texture(diffuse,uv):vec4(1.);
    if(kind==2&&texel.a<.23)discard;
    vec3 albedo=paint.rgb*tint*pow(texel.rgb,vec3(2.2));
    vec3 normal=normalize(N);
    vec3 n=bump?mappedNormal(normal):normal;
    float ao=1.;
    if(kind==3){
        float snow=smoothstep(.34,.79,n.y)*smoothstep(54.,99.,P.y+noise(P.xz*.08)*22.);
        albedo=mix(albedo*.64,vec3(.95,.94,.98),snow);
    }
    if(kind==2){
        ao=.45+.55*(1.-uv.y);
        albedo*=vec3(.48,.65,.56);
    }
    if(kind==5){
        float grass=smoothstep(.25,1.9,P.y+noise(P.xz*.6)*.68);
        albedo*=mix(vec3(.64,.62,.56),vec3(.32,.54,.2),grass);
    }
    if(P.y<.34)albedo*=.44+.56*smoothstep(-.02,.34,P.y);
    float vis=visibility(normal);
    float nl=max(dot(n,sun),0.);
    float nv=max(dot(n,V),.01);
    vec3 H=normalize(V+sun);
    float nh=max(dot(n,H),0.);
    float rough=clamp(roughness+paint.a,.06,1.);
    float a2=pow(rough,4.);
    float denom=nh*nh*(a2-1.)+1.;
    float D=a2/(3.14159*denom*denom);
    float k=(rough+1.)*(rough+1.)*.125;
    float F=.04+.96*pow(1.-max(dot(V,H),0.),5.);
    float spec=D*F/(4.*mix(nv,1.,k)*mix(nl,1.,k));
    vec3 direct=vec3(1.,.62,.31)*vis*nl*1.65;
    vec3 ambient=mix(vec3(.12,.106,.1),vec3(.39,.5,.68),n.y*.5+.5)*ao;
    vec3 c=albedo*(ambient+direct)+direct*spec;
    // Lamp locations in lodge coordinates, shared by the main and mirror passes.
    vec3 local=P-vec3(6,0,-10);
    local.xz=mat2(.852525,-.522687,.522687,.852525)*local.xz;
    local.x=abs(local.x);
    vec3 light=vec3(1.,.345,.065);
    if(dist<95.){
        float rail=distance(local,vec3(3.73,2.14,5.15));
        float door=distance(local,vec3(0,3.75,3.9));
        float glass=distance(local,vec3(1.88,2.64,3.76));
        float side=distance(vec2(local.x,local.y),vec2(3.38,2.6))+max(0.,abs(local.z)-2.);
        float bounce=1.5/(.15+rail*rail*2.)+.89/(.1+door*door*1.6)+.52/(.5+glass*glass)+.34/(.48+side*side);
        c+=light*(albedo+.024)*bounce;
    }
    if(kind==4){
        float curtain=.77+.23*sin(uv.x*76.+sin(uv.y*5.));
        float shine=.55+.47*noise(P.xy*1.3)+.36*noise(P.zy*2.7);
        float edge=smoothstep(.0,.13,uv.x);
        c=vec3(3.6,1.13,.185)*curtain*shine*(.5+.5*edge);
        if(local.z>4.9||distance(local,vec3(0,3.75,3.9))<.2)c=vec3(6.,2.8,.72);
    }
    float haze=1.-exp(-dist*.00205);
    float sunward=pow(max(0.,dot(-V,normalize(vec3(-.18,.18,-1.)))),12.);
    vec3 fog=mix(vec3(.21,.295,.395),vec3(.83,.45,.26),sunward*.65);
    c=mix(c,fog,haze);
    float mist=(1.-exp(-dist*.009))*exp(-max(0.,P.y)*.11);
    c=mix(c,fog,mist*.30);
    color=vec4(c,1);
}

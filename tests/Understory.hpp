#pragma once
#include "SceneKit.hpp"
#include <random>
#include <stb_image_write.h>

namespace grove {
// A serrated blade in local UV. The vein field feeds both colour and a
// tangent-space relief normal. The transparent margin has a green bleed.
inline void bladeTextures(Map &m) {
    constexpr int w=256,h=512;
    float height[w*h];
    std::vector<uint8_t> rgb(w*h*4,255),normal(w*h*4,255);
    std::mt19937 rng(184);
    auto byte=[](float v){return uint8_t(std::clamp(v,0.f,255.f));};
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) {
        float v=(y+.5f)/h,u=2*(x+.5f)/w-1;
        float a=abs(u-.029f*sin(8*v));
        float halfWidth=.914f*pow(std::max(.0001f,sin(3.141593f*v)),.72f)*(1.13f-.29f*v);
        float edge=halfWidth+.013f*sin(226*v+.6f*sin(37*v))-.005f*sin(454*v);
        float q=14*v-a*(1.46f+.2f*sin(21*v))-.53f*a*a+(u<0?.21f:0);
        float distance=abs(q-std::round(q));
        float mid=1-smoothstep(.005f,.036f-.023f*v,a);
        float vein=(1-smoothstep(.006f,.061f,distance))*(1-smoothstep(.12f,.93f,a));
        float cell=sin(93*a+25*v+4*sin(84*v))*sin(121*v-14*u);
        float grain=float(rng()%2048)/2048.f-.5f;
        float yellow=sin(17*v+3*sin(7*u))+sin(19*u+sin(28*v))+.75f*cell;
        float dry=smoothstep(.55f,1.f,a)+1-smoothstep(.003f,.025f,edge-a);
        float value=.85f+.11f*v+.08f*yellow+.09f*grain+.13f*vein+.46f*mid;
        vec3 color=value*vec3(108,150,51)+dry*vec3(21,3,7)+mid*vec3(27,8,21);
        int k=y*w+x;
        for(int i=0;i<3;i++)rgb[4*k+i]=byte(color[i]);
        rgb[4*k+3]=byte(255.f*smoothstep(-.004f,.004f,edge-a));
        height[k]=.75f*mid+.32f*vein+.04f*cell+.055f*grain+.19f*distance;
    }
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) {
        int k=y*w+x;
        float dx=height[k+(x+1<w)]-height[k-(x>0)];
        float dy=height[k+w*(y+1<h)]-height[k-w*(y>0)];
        vec3 n=normalize(vec3(-dx,-dy,1.f));
        for(int i=0;i<3;i++)normal[4*k+i]=byte(127.5f*(1.f+n[i]));
    }
    for(auto *pixels:{rgb.data(),normal.data()}) {
        m.images.emplace_back();
        if(!stbi_write_png_to_func([](void *ctx,void *data,int n) {
            auto &buf=static_cast<Image *>(ctx)->bytes;
            auto p=static_cast<unsigned char *>(data);buf.insert(buf.end(),p,p+n);
        },&m.images.back(),w,h,4,pixels,0))throw std::runtime_error("blade texture");
    }
}
inline void grid(std::vector<uint32_t> &indices,uint32_t base,int nx,int ny,int sx,int sy) {
    for(int y=0;y<ny;y+=sy)for(int x=0;x<nx;x+=sx) {
        uint32_t i=base+(nx+1)*y+x,j=i+sy*(nx+1),s=sx;
        indices.insert(indices.end(),{i,i+s,j,i+s,j+s,j});
    }
}
inline void branch(Batch &b,vec3 start,vec3 end,float r,float r2) {
    vec3 n=normalize(end-start);
    vec3 u=normalize(cross(n,abs(n.x)<.8?vec3(1,0,0):vec3(0,0,1))),v=cross(n,u);
    unsigned base=unsigned(b.vertices.size());
    for(int j=0;j<=1;j++)for(int i=0;i<=6;i++) {
        float az=i*1.04719755f;
        vec3 axis=u*cos(az)+v*sin(az);
        b.vertices.push_back({(j?end:start)+axis*(j?r2:r),axis,{i/6.f,float(j)}});
    }
    grid(b.indices,base,6,1,1,1);
}
inline void blade(Batch &b,vec3 p,vec3 stem,vec3 face,float len,float twist,vec3 tint) {
    vec3 side=normalize(cross(stem,face));
    vec3 up=normalize(cross(side,stem));
    uint32_t base=uint32_t(b.vertices.size());
    constexpr int cols=4,rows=8;
    for(int y=0;y<=rows;y++)for(int x=0;x<=cols;x++) {
        float u=float(x)/cols,v=float(y)/rows,s=u*2-1;
        float ridge=.037f*s*s+twist*s*v;
        float droop=.14f*v-.29f*v*v;
        vec3 point=p+len*(stem*v+side*(.244f*s)+up*(ridge+droop));
        vec3 du=normalize(side*.244f+up*(.074f*s+twist*v));
        vec3 dv=stem+up*(.14f-.58f*v+twist*s);
        Vertex vertex{point,normalize(cross(du,dv)),{u,v}};
        vertex.tangent={du,1};
        vertex.color={tint,1};
        b.vertices.push_back(vertex);
    }
    grid(b.indices,base,cols,rows,1,1);
#ifndef GAZE_BASELINE
    grid(b.levels[0].indices,base,cols,rows,2,2);
    grid(b.levels[1].indices,base,cols,rows,2,4);
    grid(b.levels[2].indices,base,cols,rows,4,8);
#endif
}
inline void bush(Map &m) {
    auto index=int(m.images.size());
    bladeTextures(m);
    lab::material(m,{.127f,.086f,.021f},.84f);
    auto &leaf=lab::material(m,vec3(1),.59f);
    auto &wood=m.batches[m.batches.size()-2];
    wood.transforms.clear();leaf.transforms.clear();
    wood.radius=leaf.radius=.97f;
    wood.center=leaf.center=vec3(0,.56f,0);
    leaf.color=index;leaf.normal=index+1;leaf.cutoff=.49f;
#ifndef GAZE_BASELINE
    wood.foliage=leaf.foliage={1.28f,.062f};
    leaf.faces=gaze::Faces::Both;leaf.alphaMode=gaze::AlphaMode::Mask;
    leaf.thickness=.00028f;leaf.extinction={3110,1380,4200};leaf.subsurface=.77f;
    leaf.levels={IndexLevel{.004f,{}},IndexLevel{.009f,{}},IndexLevel{.034f,{}}};
#endif
    std::mt19937 seed(7328);
    auto random=[&](){return float(seed()%65536)/65536.f;};
    vec3 Y(0,1,0),joint(0,-.05f,0);
    for(int j=0;j<9;j++) {
        float f=j/8.f,theta=j*2.39996f;
        vec3 axis(sin(theta),0,cos(theta)),right=cross(axis,Y);
        vec3 start=Y*(.17f+.88f*f)+.032f*axis;
        branch(wood,joint,start,.013f-.009f*f,.011f-.008f*f);
        joint=start;
        vec3 run=axis*(.43f-.28f*f)+Y*(.09f+.1f*random());
        vec3 last=start;
        for(int i=0;i<4;i++) {
            float u=(i+1)*.25f;
            vec3 next=start+run*u+Y*(.045f*sin(u*3.141592f));
            branch(wood,last,next,.0038f-.002f*u,.0034f-.002f*u);
            float sign=i%2==0?1.f:-1.f;
            vec3 d=normalize(axis*(.23f+.58f*u)+right*sign*(1.24f-u)+Y*(.09f+random()*.44f));
            vec3 face=normalize(Y+right*(random()-.5f)-axis*.24f);
            float age=random(),len=.183f+.094f*random(),twist=.12f*(random()-.5f);
            blade(leaf,next,d,face,len,twist,mix(vec3(.39f,.53f,.29f),vec3(1.f,.94f,.7f),age));
            last=next;
        }
    }
}
inline void tuft(Map &m) {
    auto &b=lab::material(m,{.18f,.255f,.047f},.84f);
    b.transforms.clear();
    b.radius=.57f;b.center={0,.12f,0};
#ifndef GAZE_BASELINE
    b.faces=gaze::Faces::Both;b.foliage={.32f,.107f};
    b.thickness=.00018f;b.extinction={3570,1590,4800};b.subsurface=.77f;
    b.levels={IndexLevel{.018f,{}},IndexLevel{.066f,{}}};
#endif
    std::mt19937 rng(8354);
    auto random=[&](){return float(rng()%65536)/65536.f;};
    for(int i=0;i<36;i++) {
        float a=random()*6.283185f,r=std::sqrt(random())*.23f;
        vec3 axis(cos(a),0,sin(a)),side(-sin(a),0,cos(a)),Y(0,1,0);
        float len=.12f+.25f*random(),spread=.06f+.14f*random();
        float sag=.16f+random()*.56f,halfWidth=.004f+.009f*random();
        vec3 tint=mix(vec3(.44f,.56f,.31f),vec3(1,.89f,.52f),random());
        auto base=uint32_t(b.vertices.size());
        for(int j=0;j<=4;j++) {
            float u=.25f*j;
            vec3 p=axis*(r+spread*u*u)+Y*(len*u*(1-sag*u)-.045f);
            vec3 along=2.f*spread*u*axis+Y*(len*(1-2*sag*u));
            vec3 n=normalize(cross(side,along));
            for(int k=0;k<2;k++) {
                Vertex v{p+(2.f*k-1.f)*halfWidth*(1.025f-u*u)*side,n,{k,u}};
                v.color={tint*(.08f+.9f*u),1};
                b.vertices.push_back(v);
            }
        }
        grid(b.indices,base,1,4,1,1);
#ifndef GAZE_BASELINE
        grid(b.levels[0].indices,base,1,4,1,2);
        grid(b.levels[1].indices,base,1,4,1,4);
#endif
    }
}
#ifdef GAZE_BASELINE
// Recreate the same subdivided, stationary planes for the original engine.
inline void crown(Batch &b) {
    auto original=std::move(b.vertices);
    b.vertices.clear();b.indices.clear();
    for(size_t k=0;k<12;k+=4) {
        auto base=uint32_t(b.vertices.size());
        for(int y=0;y<=8;y++)for(int x=0;x<=1;x++) {
            auto v=original.at(k+2*x);
            v.p=mix(v.p,original[k+2*x+1].p,float(y)/8);
            v.uv.y=float(y)/8;
            b.vertices.push_back(v);
        }
        grid(b.indices,base,1,8,1,1);
    }
}
#endif
}

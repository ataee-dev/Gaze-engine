#pragma once
#include "SceneKit.hpp"
#include <fstream>
#include <stb_image_write.h>
#include <glm/gtc/noise.hpp>
using namespace lab;
namespace {
// Tiled colour and tangent-space detail, generated once in linear space.
int granite(Map &m,bool normal) {
    constexpr int size=384;
    std::vector<unsigned char> bytes;
    auto noise=[](vec2 s) {
        float sum=0;
        for(float f:{4.f,8.f,16.f,32.f,64.f,128.f})sum+=abs(glm::perlin(s*f,vec2(f)))*std::pow(4.f/f,.34f);
        return sum;
    };
    for(int j=0;j<size;++j)for(int i=0;i<size;++i) {
        vec2 st=vec2(i,j)/float(size);
        float z=noise(st);
        vec3 rgb=vec3(std::pow(clamp(.89f-z*.58f,.085f,1.f),.4545f));
        if(normal) {
            vec3 n=normalize(vec3(z-noise(st+vec2(1.f/size,0)),z-noise(st+vec2(0,1.f/size)),.43f));
            rgb=.5f+.5f*n;
        }
        for(int k=0;k<3;++k)bytes.push_back(uint8_t(rgb[k]*255));
    }
    auto put=[](void *ctx,void *data,int n) {
        auto &v=static_cast<Image*>(ctx)->bytes;
        auto raw=static_cast<unsigned char*>(data);
        v.insert(v.end(),raw,raw+n);
    };
    if(!stbi_write_png_to_func(put,&m.images.emplace_back(),size,size,3,bytes.data(),size*3))
        throw std::runtime_error("Procedural rock texture");
    return int(m.images.size()-1);
}
Map basin() {
    auto m=scene();
    auto &water=material(m,{1,1,1},.09f);
#ifdef GAZE_BASELINE
    water.name="Water";
#else
    m.outdoor=true;
    m.lighting.sun=1;m.lighting.ambient=1;m.lighting.atmosphere=true;
    water.response=Response::Water;
#endif
    constexpr int grid=150;
    for(int j=0;j<=grid;++j)for(int i=0;i<=grid;++i) {
        vec2 st=vec2(i,j)/float(grid),p=2.f*st-1.f;
        p*=abs(p)*405.f;
        auto k=uint32_t(water.vertices.size()),s=grid+1u;
        water.vertices.push_back({{p.x,0,-p.y},{0,1,0},st});
        if(i && j)water.indices.insert(water.indices.end(),{k-s-1,k-s,k,k-s-1,k,k-1});
    }
    auto &pier=material(m,vec3(.11),.7f);
#ifdef GAZE_BASELINE
    pier.name="Asphalt"; // The baseline selects the outdoor shaders by this name.
#else
    pier.response=Response::Road;
#endif
    box(pier,{42,.26,0},{25,.52,3.8});
    auto &mountains=material(m,vec3(1),.82f);
    int graniteColor=granite(m,false),graniteNormal=granite(m,true);
    mountains.color=graniteColor;mountains.normal=graniteNormal;
    mountains.normalScale=.71f;
    constexpr int rays=824,rings=146;
    auto height=[](vec2 p) {
        float r=length(p);
        vec2 axis=p/max(.01f,r);
        float channel=smoothstep(.03f,.42f,abs(dot(axis,normalize(vec2(.84f,.53f)))));
        float crest=0,amp=1;
        vec2 q=p*.0043f;
        for(int octave=0;octave<7;++octave) {
            crest+=amp*(.58f-abs(glm::perlin(q)));
            q=q*2.08f+vec2(4.13f,7.88f);
            amp*=.49f;
        }
        float hills=std::max(.08f,.36f+crest*.69f);
        float coast=std::max(0.f,r-42.f-77.f*abs(axis.y)-glm::perlin(.009f*p)*89.f);
        return -2.f+coast*(.052f+.235f*channel)*hills*(.8f+.2f*sin(r*.037f));
    };
    for(int j=0;j<=rings;++j)for(int i=0;i<=rays;++i) {
        float angle=6.283185307f*i/rays,r=15.f+1140.f*std::pow(float(j)/rings,1.58f);
        vec2 p=r*vec2(cos(angle),sin(angle)),dx(1.7f,0),dz(0,1.7f);
        float y=height(p);
        vec3 n=normalize(vec3(height(p-dx)-height(p+dx),3.4f,height(p-dz)-height(p+dz)));
        float rock=smoothstep(.02f,.36f,1.f-n.y)+.54f*smoothstep(10.f,92.f,y);
        vec3 tint=mix(vec3(.038,.074,.039),vec3(.25,.208,.175),std::min(1.f,rock));
        float snow=smoothstep(98.f,155.f,y+26.f*glm::perlin(p*.036f))*smoothstep(.48f,.86f,n.y);
        tint=mix(tint,vec3(.87,.916,.95),snow);
        auto k=uint32_t(mountains.vertices.size()),s=rays+1u;
        Vertex v{{p.x,y,p.y},n,(p+vec2(.17f,.25f)*y)*.034f};
        v.color=vec4(tint,1);
        mountains.vertices.push_back(v);
        if(i && j)mountains.indices.insert(mountains.indices.end(),{k-s-1,k-s,k,k-s-1,k,k-1});
    }
    auto &rocks=material(m,{.18,.16,.13},.92f);
    rocks.color=graniteColor;rocks.normal=graniteNormal;
    for(int i=0;i<96;i++) {
        float size=.34f+1.35f*std::pow(abs(sin(float(i)*3.98f)),2.f);
        vec3 center{(i%2?-1.f:1.f)*(6.6f+float(i)*.79f+4.9f*sin(i*1.94f)),
                    -.21f,((i/2)%2?-1.f:1.f)*(5.6f+i*.76f+5.4f*cos(i*4.83f))};
        size_t first=rocks.vertices.size();
        sphere(rocks,vec3(0),1,6);
        for(size_t j=first;j<rocks.vertices.size();++j) {
            auto &v=rocks.vertices[j];
            vec3 scale=vec3(1.1f,.71f,1.2f)*size;
            v.p=center+scale*v.p*(1.f+.25f*glm::perlin(v.p*2.17f+center));
            v.n=normalize(v.n/scale);
        }
    }
    auto &fir=material(m,{.036f,.065f,.037f});
    // Grouped shoreline trees built from whorls of uneven radial branches.
    for(int i=0;i<2200;++i) {
        float az=6.2831853f*fract(i*.618034f);
        float radius=65.f+140.f*fract(i*.23457f);
        vec2 p=radius*vec2(cos(az),sin(az));
        float y=height(p);
        if(y<.3f || y>24.f || glm::perlin(p*.048f)<-.12f)continue;
        float size=(3.f+fract(i*.133955f)*5.5f)*(.93f+.13f*sin(az*8.6f));
        for(int layer=0;layer<3;layer++) {
            vec3 base(p.x,y+size*(.195f*layer-.058f),p.y);
            for(int k=0;k<6;++k) {
                auto edge=[&](int side) {
                    float t=side*1.04719755f+float(layer)*.47f;
                    return base+size*(.192f-.035f*layer)*vec3(cos(t),-.13f*abs(cos(4*t)),sin(t));
                };
                vec3 a=edge(k),b=edge(k+1),top=base+vec3(0,size*(.78f-.078f*layer),0);
                vec3 n=normalize(cross(top-a,b-a));
                auto index=uint32_t(fir.vertices.size());
                for(vec3 q:{a,top,b})fir.vertices.push_back({q,n,vec2(0)});
                fir.indices.insert(fir.indices.end(),{index,index+1,index+2});
            }
        }
    }
    return m;
}
}

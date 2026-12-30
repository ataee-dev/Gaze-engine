#include "Frond.hpp"
#include "SceneKit.hpp"
#include <stb_image_write.h>
#include <fstream>
#include <iomanip>
#include <sstream>
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
Map gallery(bool opaque=false,bool reverse=false) {
    auto m=scene();
    auto &porcelain=material(m,{.68,.64,.56},.38f);
    quad(porcelain,{0,0,0},{22,0,0},{0,0,-22});
    auto &plinth=material(m,{.143,.161,.173},.29f,.22f);
    box(plinth,{0,.17f,0},{5.45f,.34f,3.8f});
    auto &top=material(m,{.76,.77,.71},.24f);
    box(top,{0,.35f,0},{5.56f,.041f,3.91f});
    auto &brass=material(m,{.68,.33,.06},.27f,.76f);
    box(brass,{0,.285f,0},{5.47f,.024f,3.82f});
    for(float side:{-1.f,1.f})for(float z:{-1.42f,1.42f}) {
        box(brass,{side*2.08f,.578f,z},{.53f,.43f,.53f});
        box(brass,{side*2.08f,.799f,z},{.58f,.068f,.58f});
    }
    auto &leaves=material(m,vec3(1),.54f);
    leaves.color=frond(m);leaves.cutoff=.5f;
#ifndef GAZE_BASELINE
    leaves.alphaMode=gaze::AlphaMode::Mask;leaves.faces=gaze::Faces::Both;
    m.lighting.sun=1.f;m.lighting.ambient=.82f;
    m.lighting.emissiveProxies=false;
    for(float side:{-1.f,1.f}) {
        auto &l=m.lighting.lights.emplace_back();
        l.position={side*2.8f,4.2f,2.4f};l.color=side>0?vec3(.69,.85,1.):vec3(1.,.79,.53);
        l.intensity=10.f;l.range=8.f;
    }
#endif
    for(float side:{-1.f,1.f})for(float z:{-1.42f,1.42f})for(int i=0;i<8;i++) {
        float a=float(i)*2.399963f;
        vec3 axis(cos(a),0,sin(a));
        vec3 up=vec3(0,.71f+.082f*i,0)+axis*(.14f+.046f*i);
        quad(leaves,vec3(side*2.08f,.8f,z)+up*.5f,cross(axis,vec3(0,.61f,0)),up);
    }
    auto first=m.batches.size();
    auto sheet=[&](vec3 color,float a)->Batch& {
        auto &b=material(m,color,.21f,.03f);
        b.alpha=opaque?1.f:a;
#ifndef GAZE_BASELINE
        if(!opaque)b.alphaMode=gaze::AlphaMode::Blend;
        b.faces=gaze::Faces::Both;
#endif
        return b;
    };
    sphere(sheet({.93,.028,.021},.55f),{.61f,1.28f,.22f},.908f,36);
    sphere(sheet({.018,.66,.085},.47f),{-.62f,1.28f,.22f},.908f,36);
    sphere(sheet({.028,.24,1.},.62f),{0,1.92f,-.41f},.936f,36);
    quad(sheet({1.,.47,.05},.31f),{0,1.1f,1.09f},{2.54f,0,.98f},{0,1.43f,0});
    quad(sheet({.012,.72,.92},.43f),{0,1.1f,1.09f},{2.54f,0,-.98f},{0,1.43f,0});
    if(reverse)std::reverse(m.batches.begin()+first,m.batches.end());
    return m;
}
#ifndef GAZE_BASELINE
void analytic(const fs::path &out) {
    auto m=scene();
    auto card=[&](vec3 color,float opacity,float z,float tilt) {
        auto &a=material(m,color);
        a.unlit=true;a.alpha=opacity;
        if(opacity<1)a.alphaMode=gaze::AlphaMode::Blend;
        quad(a,{0,0,z},{4.f,0,tilt},{0,3.f,0});
    };
    card({0,0,1},1,-1,0);
    card({1,1,1},.9f,-1.5f,0); // hidden by opaque depth
    card({1,0,0},.5f,0,1);
    card({0,1,0},.4f,0,-1);
    card({1,1,0},0.f,.85f,0); // should not consume a layer
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,0,3},{0,0,0},31);
    std::ofstream log(out/"layers.csv");
    log<<"case,layers,red,green,blue,error\n";
    for(auto count:{0,1,2,6,0}) {
        c.graphics.transparencyLayers=count;
        auto stats=r->draw(c,193,113,0);
        require(stats.transparencyLayers==count,"peel selection");
        for(int x:{42,150}) {
            auto expected=x<96?vec3(.3f,.4f,.3f):vec3(.5f,.2f,.3f);
            auto rgb=r->readRadiance(x,56);
            float error=length(rgb-expected);
            log<<(x<96?"left":"right")<<count<<','<<count<<','<<rgb.r<<','<<rgb.g<<','<<rgb.b<<','<<error<<std::endl;
            if(count)require(error<.002f,"ordered coverage mismatch");
            require(glGetError()==GL_NO_ERROR,"layer GL state");
        }
    }
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto c=camera({.29f,1.96f,6.51f},{0,1.48f,0},33);
    c.grade.exposure=-.56f;
    std::ofstream log(out/"gallery.csv");
    log<<"case,wall_ms,layers,draws\n";
    auto capture=[&](Renderer &r,std::string name) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r.draw(c,w,h,0);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<" "<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
        require(glGetError()==GL_NO_ERROR,"gallery GL state");
        log<<name<<','<<elapsed<<','<<stats.transparencyLayers<<','<<stats.draws<<std::endl;
#endif
        r.save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    auto r=createOpenGL(gallery(),{false,true,2});
    capture(*r,"original");
#else
    analytic(out);
    auto opaque=createOpenGL(gallery(true),{false,true,2});
    capture(*opaque,"opaque");
    opaque.reset();
    auto initial=c;
    for(bool reverse:{false,true}) {
        c=initial;
        auto r=createOpenGL(gallery(false,reverse),{false,true,2});
        if(!reverse)capture(*r,"weighted");
        c.graphics.transparencyLayers=6;
        capture(*r,reverse?"reversed":"ordered");
        if(w==640) {
            std::string folder=reverse?"reverse":"motion";
            fs::create_directories(out/folder);
            for(int i=0;i<=24;i++) {
                float a=6.283185307f*float(i%24)/24.f;
                c.eye=vec3(6.51f*sin(a)+.29f*cos(a),1.96f+.41f*sin(a*2),6.51f*cos(a)-.29f*sin(a));
                std::ostringstream name;
                name<<folder<<"/f"<<std::setw(3)<<std::setfill('0')<<i;
                capture(*r,name.str());
            }
        }
        if(!reverse && w<1000) {
            c.graphics.quality=1;capture(*r,"medium");
            c.graphics.quality=0;capture(*r,"low");
        }
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

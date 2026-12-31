#include "SceneKit.hpp"
#include <fstream>
using namespace lab;
namespace {
Map warehouse() {
    Map m=scene();
    material(m,{.25f,.28f,.33f},.33f,.1f);
    material(m,vec3(.11f),.52f,.35f);
    material(m,{.37f,.29f,.19f});
    material(m,{.68f,.36f,.04f});
    material(m,vec3(.8f));
    auto &wall=m.batches[0],&steel=m.batches[1],&oak=m.batches[2],&tape=m.batches[3],&lens=m.batches[4];
    lens.emissive=vec3(2);
    quad(wall,{0,0,-28},{0,0,72},{36,0,0});
    quad(wall,{0,5.3f,-28},{36,0,0},{0,0,72});
    quad(wall,{0,2.65f,-64},{36,0,0},{0,5.3f,0});
    for(float side:{-1.f,1.f}) {
        quad(wall,{side*18,2.65f,-28},{0,0,72*side},{0,5.3f,0});
        quad(tape,{side*2.52f,.005f,-28},{0,0,72},{.085f,0,0});
    }
    for(int row=0;row<24;row++) {
        float z=3.5f-row*2.72f;
        box(steel,{0,5,z},{36,.38f,.16f});
        for(int col=0;col<12;col++) {
            float x=3.f*col-16.5f;
            box(steel,{x,4.65f,z},{.045f,.62f,.045f});
            box(steel,{x,4.32f,z},{.84f,.14f,.38f});
            box(lens,{x,4.22f,z},{.76f,.07f,.31f});
#ifndef GAZE_BASELINE
            auto &l=m.lighting.lights.emplace_back();
            l.position={x,4.02f,z};
            l.range=5.45f;
            l.intensity=10.f;
            l.color=((row/3+col/3)%2)?vec3(1,.46f,.14f):vec3(.2f,.58f,1);
#endif
        }
        for(float side:{-1.f,1.f})for(float lane:{3.6f,9.6f,15.6f}) {
            float x=side*lane;
            box(steel,{x,2.6f,z},{.22f,5.2f,.22f});
            box(tape,{x,.42f,z},{.27f,.84f,.27f});
            for(int tier=0;tier<3;++tier) {
                float y=tier*1.28f+.24f;
                box(steel,{x,y,z-1.36f},{1.6f,.13f,2.72f});
                if((row*7+int(lane)+tier)%5!=1) {
                    box(oak,{x,y+.56f,z-1.36f},{1.38f,.98f,2.17f});
                    for(float end:{-1.f,1.f})
                        box(steel,{x,y+.56f,z-1.36f+end*.63f},{1.39f,1,.045f});
                }
            }
        }
    }
    return m;
}
}
int main(int argc,char **argv)try {
    if(argc<4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto m=warehouse();
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,1.84f,4.9f},{0,2.18f,-8},67);
    std::ofstream log(out/"scaling.csv");
    log<<"frame,width,height,lights,cells,references,peak,overflow,submit_ms,wall_ms\n";
    auto capture=[&](std::string name) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<"  "<<ms<<std::endl;
        log<<name<<','<<w<<','<<h;
#ifndef GAZE_BASELINE
        log<<','<<stats.lights<<','<<stats.clusterCells<<','<<stats.lightReferences<<','<<stats.maxLights
           <<','<<stats.clusterOverflow;
#else
        log<<",,,,,";
#endif
        log<<','<<stats.cpuMs<<','<<ms<<std::endl;
        if(!name.starts_with("warm"))r->save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    std::vector<unsigned char> reference(size_t(w)*h*4);
    auto check=[&](bool save){
        std::vector<unsigned char> pixels(reference.size());
        glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(pixels.size()),pixels.data());
        if(save)reference.swap(pixels);
        else if(pixels!=reference)throw std::runtime_error("Clustered and exhaustive frames differ");
    };
    if(argc==5) {
        int count=std::stoi(argv[4]);
        for(int i=0;i<count;++i) {
            float t=6.2831853f*i/(count-1);
            c.eye={1.16f*sin(t),1.84f,-3.1f+8*cos(t)};
            c.target={0,2.18f,c.eye.z-12.9f};
            c.graphics.clustered=false;
            capture("check"+std::to_string(i));
            check(true);
            c.graphics.clustered=true;
            capture("f"+std::to_string(i+100));
            check(false);
        }
        return 0;
    }
    auto rig=m.lighting;
    capture("warmup");
    for(int n:{32,96,192,288}) {
        rig.lights.assign(m.lighting.lights.begin(),m.lighting.lights.begin()+n);
        r->lighting(rig);
        if(n==288) {
            c.graphics.clustered=false;
            capture("exhaustive");check(true);
        }
        c.graphics.clustered=true;
        capture("lights"+std::to_string(n));
        if(n==288)check(false);
    }
    c.graphics.clusterDebug=true;
    capture("heatmap");
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

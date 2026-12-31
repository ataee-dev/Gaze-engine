#include "SceneKit.hpp"
#include <fstream>
#include <stb_image_write.h>
using namespace lab;
int main(int argc,char **argv)try {
    if(argc<4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    bool ibl=argc==5 && std::string(argv[4])=="ibl";
    auto m=scene();
    auto &wall=material(m,vec3(.21f,.226f,.26f),.95f);
    quad(wall,{0,4,-.63f},{18,0,0},{0,10,0});
    for(int row=0;row<7;row++)for(int col=0;col<7;col++) {
        auto color=ibl?(row<4?vec3(.77f,.025f,.012f):vec3(.96f)):vec3(.83f,.32f,.054f);
        auto &sample=material(m,color,.06f+col*.94f/6.f,ibl?(row<4?row/3.f:1.f):row/6.f);
        sphere(sample,{(col-3)*1.045f,7.135f-row*1.045f,0},.465f);
    }
#ifndef GAZE_BASELINE
    m.lighting.ambient=1;
    auto &key=m.lighting.lights.emplace_back();
    key.type=gaze::LightType::Directional;
    key.direction={.48f,-.5f,-.74f};
    key.intensity=ibl?0:2.4f;
    if(ibl) {
        m.lighting.ambient=2.8f;
    }
#endif
    if(ibl) {
        for(int row=4;row<7;row++)for(int col=0;col<7;col++) {
            auto &b=m.batches[1+row*7+col];
            b.occlusion=0;
            b.strength=.4f*(row-4);
        }
        // Constant black AO. Strength changes by row to isolate specular occlusion.
        auto &data=m.images.emplace_back().bytes;
        unsigned char black[4]={0,0,0,255};
        auto append=[](void *dst,void *src,int n){
            auto &v=*static_cast<std::vector<unsigned char>*>(dst);
            auto first=static_cast<unsigned char*>(src);
            v.insert(v.end(),first,first+n);
        };
        if(!stbi_write_png_to_func(append,&data,1,1,4,black,4))throw std::runtime_error("AO PNG");
    }
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,4,13},{0,4,0},33.5f);
    c.grade.exposure=-.5f;
    std::ofstream log(out/"materials.csv");
    log<<"case,width,height,triangles,wall_ms\n";
    auto capture=[&](std::string name) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
#ifndef GAZE_BASELINE
        if(c.graphics.filteredIBL && !stats.filteredIBL)throw std::runtime_error("IBL unavailable");
#endif
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<"  "<<ms<<std::endl;
        log<<name<<','<<w<<','<<h<<','<<stats.triangles<<','<<ms<<std::endl;
        r->save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    if(ibl) {
        c.graphics.multipleScattering=true;
        capture("unfiltered");
        c.graphics.filteredIBL=true;
        capture("filtered");
        r->saveEnvironment(out/"debug");
        c.graphics.environmentYaw=1.57079633f;
        capture("rotated");
        return 0;
    }
    capture("single");
    c.graphics.multipleScattering=true;
    capture("multiple");
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

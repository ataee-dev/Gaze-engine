#include "Workshop.hpp"
#include <fstream>
using namespace lab;
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto m=workshop();
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({2.07f,1.33f,4.27f},{0,.38f,.12f},37);
    c.grade.exposure=-.31f;
    std::ofstream log(out/"contact.csv");
    log<<"case,wall_ms,steps,changed,brightened\n";
    std::vector<uint8_t> before;
    auto capture=[&](std::string mode) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0.f);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::vector<uint8_t> rgb(size_t(w)*h*4);
        glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(rgb.size()),rgb.data());
        int changes=0,bright=0,steps=0;
        if(!before.empty())for(int i=0;i<w*h;i++) {
            int delta=0;
            for(int k=0;k<3;k++)delta+=int(rgb[4*i+k])-before[4*i+k];
            changes+=std::abs(delta)>12;
            bright+=delta>12;
        }
#ifndef GAZE_BASELINE
        steps=stats.contactSteps;
#endif
        log<<mode<<','<<elapsed<<','<<steps<<','<<changes<<','<<bright<<std::endl;
        std::cout<<mode<<"  "<<elapsed<<" ms  changed="<<changes<<" bright="<<bright<<std::endl;
        r->save(out/(mode+".png"));
        if((mode=="indirect-contact" || mode=="direct-ao") && before!=rgb)
            throw std::runtime_error("Light terms are not isolated");
        if(mode=="contact" && (changes<w*h/10000 || bright>changes/6 || changes>w*h/6))
            throw std::runtime_error("Unexpected shadow coverage");
        before=std::move(rgb);
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    auto &g=c.graphics;g.sunFilter=2;
    capture("off");
    g.contactShadows=true;
    capture("contact");
    g.contactDebug=true;
    capture("visibility");
    g.contactDebug=false;g.contactShadows=false;g.ao=.85f;
    capture("ao");
    g.contactShadows=true;
    capture("combined");
    if(w<1000) {
        auto rig=m.lighting;
        rig.sun=0;
        r->lighting(rig);
        g.ao=0;g.contactShadows=false;
        capture("indirect");
        g.contactShadows=true;
        capture("indirect-contact");
        rig.sun=1;rig.ambient=0;
        r->lighting(rig);
        capture("direct");
        g.ao=1;
        capture("direct-ao");
        g.quality=0;
        capture("low");
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

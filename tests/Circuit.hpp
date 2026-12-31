#pragma once
#include "Coupe.hpp"
#include "Frond.hpp"
namespace lab {
inline void wire(Batch &b,vec3 p,vec3 q,float thickness) {
    auto u=q-p;
    quad(b,(p+q)*.5f,u,normalize(vec3(-u.y,u.x,0))*thickness);
}
inline Map circuit(size_t &parts) {
    auto m=scene();
    coupe(m,20);
    parts=m.batches.size();
    auto &asphalt=material(m,{.077f,.093f,.106f},.6f);
    quad(asphalt,{0,0,0},{42,0,0},{0,0,-30});
    auto &concrete=material(m,{.76f,.72f,.55f},.62f);
    box(concrete,{0,2.1f,-4.5f},{36,4.2f,.25f});
    box(concrete,{0,.17f,-2.61f},{35,.34f,.45f});
    for(float z:{-1.91f,1.77f,1.94f})quad(concrete,{0,.009f,z},{28,0,0},{0,0,-.076f});
    auto &gate=material(m,{.018f,.033f,.047f},.49f,.31f);
    for(int i=-7;i<=7;++i)box(gate,{1.72f*i,1.44f,-2.8f},{.054f,2.88f,.055f});
    for(float y:{.48f,2.67f})box(gate,{0,y,-2.8f},{26,.043f,.07f});
    for(int i=-74;i<=74;i++)for(float a:{-1.f,1.f})
        wire(gate,{.144f*i,.48f,-2.84f},{.144f*i+a*1.17f,2.67f,-2.84f},.013f);
    for(int j=0;j<4;j++)for(int i=-22;i<22;i++) {
        auto point=[&](float x){return vec3(x,3.04f+.211f*j+.018f*x*x,-2.87f);};
        wire(gate,point(i*.5f),point((i+1)*.5f),.017f);
    }
    auto &warning=material(m,{.91f,.184f,.031f},.37f);
    for(int i=-6;i<6;i++)box(warning,{1.45f*i,.24f,-2.32f},{.72f,.15f,.12f});
    auto &plants=material(m,vec3(1),.6f);
    plants.color=frond(m);plants.cutoff=.5f;
#ifndef GAZE_BASELINE
    plants.alphaMode=gaze::AlphaMode::Mask;plants.faces=gaze::Faces::Both;
    m.lighting.sun=1;m.lighting.ambient=.78f;m.lighting.atmosphere=false;m.lighting.emissiveProxies=false;
#endif
    for(float side:{-1.f,1.f})for(int i=0;i<36;i++) {
        float a=float(i)*2.399963f;
        vec3 axis(cos(a),0,sin(a));
        vec3 up=vec3(0,1.07f+.75f*std::sin(a*14),0)+axis*(.4f+.025f*i);
        quad(plants,vec3(side*(4.f+.35f*std::cos(a)),.3f,-2.2f)+up*.5f,cross(axis,vec3(0,.71f,0)),up);
    }
    return m;
}
}

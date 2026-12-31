#pragma once
#include "Coupe.hpp"
#include <fstream>
using namespace lab;
namespace {
Map avenue() {
    auto m=scene();
    coupe(m);
    auto &road=material(m,{.081f,.094f,.108f},.77f);
#ifdef GAZE_BASELINE
    road.name="Asphalt"; // The old shader uses this literal to enable driving mode.
#else
    m.outdoor=true;
    road.response=Response::Road;
    road.inReflectionCapture=false;
    m.lighting.sun=1;m.lighting.ambient=1;m.lighting.atmosphere=true;
    m.lighting.emissiveProxies=false;
    gaze::ReflectionBox volume;
    volume.origin={0,1.55f,-2};volume.low={-5.8f,-.5f,-28};volume.high={5.8f,9,10};
    volume.influenceLow=volume.low;volume.influenceHigh=volume.high;
    m.reflections.push_back(volume);
#endif
    quad(road,{0,0,-38},{10.4f,0,0},{0,0,-100});
    for(auto &v:road.vertices)v.uv={v.p.x,-v.p.z};
    auto &stone=material(m,{.21,.226,.237},.63f);
    for(float side:{-1.f,1.f}) {
        box(stone,{side*6.4f,.02f,-36},{2.5f,.28f,96});
        for(int i=0;i<80;i++)box(stone,{side*5.094f,.065f,8-i*1.15f},{.17f,.13f,1.14f});
    }
    auto &rail=material(m,{.046f,.064f,.078f},.27f,.58f);
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<17;i++) {
            float z=6.f-i*5.2f;
            box(rail,{side*5.42f,2.5f,z},{.13f,5.f,.14f});
            box(rail,{side*4.77f,4.92f,z},{1.49f,.165f,.215f});
            box(rail,{side*5.42f,.48f,z},{.266f,.7f,.28f});
        }
        for(int i=0;i<60;i++)box(rail,{side*6.f,.67f,9.f-i*1.52f},{.066f,1.23f,.075f});
        box(rail,{side*6.f,1.25f,-36},{.097f,.073f,92.f});
    }
    for(int i=0;i<22;i++) {
        auto &tower=material(m,vec3(.056f,.068f,.093f)*(.66f+.18f*float(i%5)),.44f,.14f);
        float height=6.f+float(i*11%21);
        float side=i%2==0?1.f:-1.f;
        float z=2.f-i*3.86f;
        box(tower,{side*(10.3f+.81f*(i%3)),height*.5f,z},{5.52f,height,7.56f});
        auto &windows=material(m,{.092,.153,.212},.15f,.52f);
        for(int j=0;j<int(height/2.34f);j++)
            box(windows,{side*(10.3f+.81f*(i%3)),1.64f+j*2.34f,z},{5.59f,1.61f,7.59f});
        auto &flats=material(m,vec3(.22f));
        flats.emissive=vec3(1.34f,.82f,.42f)*(.22f+.24f*float(i%5));
        for(int j=0;j<int(height/2.34f);j++)for(int k=0;k<5;k++)if((i*33+j*13+k*7)%11<4)
            box(flats,{side*(7.46f+.81f*(i%3)),1.69f+j*2.34f,z-2.86f+1.4f*k},{.144f,1.23f,1.1f});
    }
    for(float side:{-1.f,1.f}) {
        auto &lamp=material(m,vec3(.72f),.17f);
        lamp.emissive=side>0?vec3(5.1f,2.45f,.68f):vec3(.56f,2.86f,5.2f);
        for(int i=0;i<16;++i) {
            float z=6.f-i*5.2f;
            box(lamp,{side*4.61f,4.82f,z},{1.12f,.064f,.171f});
            box(lamp,{side*5.347f,2.81f,z},{.058f,3.85f,.067f});
#ifndef GAZE_BASELINE
            auto &l=m.lighting.lights.emplace_back();
            l.position={side*4.56f,4.67f,z};l.color=lamp.emissive/5.f;
            l.intensity=32.f;l.range=9.6f;
#endif
        }
    }
    return m;
}
}

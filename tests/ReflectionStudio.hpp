#pragma once
#include "Coupe.hpp"
namespace lab {
inline Map room(bool car) {
    auto m=scene();
    if(car) {
        coupe(m,14);
        for(auto &b:m.batches) {
            b.coat=0;
            b.transforms[0]=glm::rotate(mat4(1),-.58f,vec3(0,1,0));
#ifndef GAZE_BASELINE
            b.response=Response::Standard;
#endif
        }
    } else {
        for(int i=-1;i<=1;i++) {
            auto &b=material(m,vec3(.92f,.89f,.85f),i==0?.06f:i<0?.18f:.34f,1);
            sphere(b,{1.9f*i,i==0?1.36f:.96f,0},i==0?.92f:.72f,24);
        }
        auto &pedestal=material(m,{.083f,.076f,.092f},.47f,.29f);
        for(int i=-1;i<=1;i++)box(pedestal,{1.9f*i,i==0?.22f:.12f,0},{1.19f,i==0?.44f:.24f,1.19f});
    }
    auto &wall=material(m,vec3(.61f),.86f);
    quad(wall,{0,2,-3.6f},{8,0,0},{0,4,0});
    quad(wall,{0,4,2},{8,0,0},{0,0,12});
    quad(wall,{0,2,7.6f},{-8,0,0},{0,4,0});
    auto &floor=material(m,{.165f,.175f,.18f},.15f,.4f);
    quad(floor,{0,0,2},{8,0,0},{0,0,-12});
    for(float side:{-1.f,1.f}) {
        auto &panel=material(m,side<0?vec3(.6,.094,.36):vec3(.05,.46,.31),.69f);
        quad(panel,{side*4,2,2},{0,0,side*12},{0,4,0});
        for(int i=0;i<7;i++)box(panel,{side*(3.74f-i*.108f),2,-3.47f},{.062f,4,.2f});
        auto &light=material(m,vec3(.8f),.74f);
        light.emissive=vec3(4.5f,4.35f,4.21f);
        box(light,{side*2.7f,3.98f,1},{.45f,.031f,8.48f});
        box(light,{side*3.68f,2,2.52f},{.033f,3.93f,.57f});
        box(light,{side*2.81f,2,-3.49f},{.047f,4,.033f});
    }
    auto &softbox=material(m,vec3(.2f),.85f);
    softbox.emissive={3.25f,3.36f,3.7f};
    box(softbox,{0,3.25f,-3.48f},{3.95f,.33f,.061f});
    // The cyan panel is wholly behind the eye, outside both the colour and depth images.
    auto &hidden=material(m,vec3(.055f),.88f);
    hidden.emissive={.042f,4.27f,1.91f};
    box(hidden,{0,1.36f,7.35f},{1.92f,1.29f,.08f});
#ifndef GAZE_BASELINE
    m.lighting.sun=0;m.lighting.ambient=0;m.lighting.atmosphere=false;
    m.lighting.emissiveProxies=false;
    for(float x:{-1.6f,1.6f}) {
        auto &source=m.lighting.lights.emplace_back();
        source.position={x,3.64f,.8f};
        source.intensity=10.f;source.radius=.19f;
    }
#endif
    return m;
}
inline Camera studioCamera(bool car) {
    auto c=camera(car?vec3(0,1.14f,5.2f):vec3(0,1.36f,5),car?vec3(0,.82f,0):vec3(0,1.36f,0),43);
    c.grade.exposure=-.25f;
    return c;
}
}

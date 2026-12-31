#pragma once
#include "SceneKit.hpp"
namespace lab {
inline Map workshop() {
    auto m=scene();
#ifndef GAZE_BASELINE
    m.lighting.sun=1;m.lighting.ambient=.64f;m.lighting.atmosphere=false;
#endif
    auto &wall=material(m,{.65,.62,.56},.78f);
    quad(wall,{0,0,0},{52,0,0},{0,0,-68});
    quad(wall,{4,2.4,-2},{0,0,24},{0,4.8,0});
    quad(wall,{0,1.9,-15},{54,0,0},{0,3.8,0});
    auto &timber=material(m,{.32,.128,.045},.52f);
    box(timber,{-.21f,.796f,-1.7f},{2.38f,.072f,.87f});
    box(timber,{-.21f,.26f,-2.05f},{2.25f,.18f,.05f});
    for(float side:{-1.f,1.f}) {
        box(timber,{side*.98f-.24f,.46f,.13f},{.58f,.054f,.52f});
        box(timber,{side*.98f-.24f,.92f,-.105f},{.58f,.24f,.036f});
    }
    auto &steel=material(m,{.038,.052,.068},.34f,.58f);
    for(float x:{-1.f,1.f})for(float z:{-1.f,1.f}) {
        box(steel,{1.067f*x-.21f,.38f,-1.7f+.352f*z},{.045f,.76f,.045f});
        for(float side:{-1.f,1.f}) {
            float height=z<0?1.06f:.45f;
            box(steel,{side*.98f-.24f+x*.22f,height*.5f,.13f+.21f*z},{.034f,height,.034f});
        }
    }
    for(float x:{-1.f,1.f})box(steel,{x*1.065f-.21f,.095f,-1.7f},{.035f,.055f,.73f});
    auto &paper=material(m,{.71,.56,.31},.65f);
    box(paper,{-.32f,.255f,.71f},{.609f,.51f,.54f});
    box(paper,{-.108f,.136f,1.243f},{.37f,.272f,.4f});
    box(paper,{.295f,.085f,.73f},{.275f,.17f,.22f});
    auto &tape=material(m,{.78,.74,.57},.61f);
    box(tape,{-.32f,.255f,.71f},{.085f,.513f,.543f});
    box(tape,{-.108f,.136f,1.243f},{.06f,.275f,.403f});
    auto &tire=material(m,{.034f,.036f,.039f},.84f);
    for(int k=0;k<3;k++) {
        vec3 p={1.43f,.412f,.76f-.48f*k};
        for(int i=0;i<64;i++) {
            float t=i*6.2831853f/64;
            auto begin=tire.vertices.size();
            box(tire,{0,0,0},{.159f,.05f,.24f});
            for(size_t j=begin;j<tire.vertices.size();j++) {
                auto &v=tire.vertices[j];
                auto rot=mat3(glm::rotate(mat4(1),t,vec3(0,0,1)));
                v.p=p+rot*(v.p+vec3(.332f,0,0));
                v.n=rot*v.n;
            }
        }
    }
    auto &rim=material(m,{.31,.38,.43},.29f,.79f);
    for(int k=0;k<3;k++) {
        size_t begin=rim.vertices.size();
        sphere(rim,vec3(0),1,16);
        for(size_t j=begin;j<rim.vertices.size();j++) {
            auto &v=rim.vertices[j];vec3 scale(.263f,.263f,.107f);
            v.p=vec3(1.43f,.412f,.76f-.48f*k)+v.p*scale;
            v.n=normalize(v.n/scale);
        }
    }
    return m;
}
}

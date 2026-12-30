#pragma once
#include "SceneKit.hpp"
namespace lab {
struct Office {
    Map map=scene();
    int door,panel;
    Office() {
        auto &shell=material(map,vec3(.76,.735,.68));
        box(shell,{0,-.1f,0},{6.8f,.2f,7});
        box(shell,{0,3.45f,0},{6.8f,.2f,7});
        box(shell,{0,1.675f,-3.1f},{6.8f,3.35f,.2f});
        for(float side:{-1.f,1.f}) {
            box(shell,{side*3.3f,1.675f,0},{.2f,3.35f,7});
            box(shell,{side*2.1f,1.675f,-.8f},{2.2f,3.35f,.18f});
        }
        box(shell,{0,2.985f,-.8f},{2, .73f,.18f});
        material(map,{.46f,.234f,.124f},.56f);
        material(map,vec3(.105f),.42f,.5f);
        material(map,{.18f,.31f,.29f});
        auto &oak=map.batches[1],&frame=map.batches[2],&fabric=map.batches[3];
        for(float side:{-1.f,1.f}) {
            float x=side*2.1f;
            box(oak,{x,.76f,.7f},{1.15f,.085f,2.4f});
            for(float a:{-1.f,1.f})for(float b:{-1.f,1.f})
                box(frame,{x+a*.46f,.37f,.7f+b*1.05f},{.065f,.74f,.065f});
            for(float z:{.05f,1.25f}) {
                box(fabric,{side*1.34f,.45f,z},{.5f,.09f,.52f});
                box(fabric,{side*1.10f,.73f,z},{.085f,.55f,.52f});
                for(float a:{-1.f,1.f})for(float b:{-1.f,1.f})
                    box(frame,{side*1.34f+a*.18f,.21f,z+b*.21f},{.04f,.42f,.04f});
                box(frame,{x,.82f,z},{.32f,.025f,.3f});
                box(frame,{x,1.f,z},{.055f,.34f,.065f});
                box(frame,{x,1.22f,z},{.075f,.53f,.84f});
            }
            for(int j=0;j<12;++j)box(oak,{side*(1.16f+.166f*j),2.13f,-.686f},{.056f,1.7f,.042f});
        }
        auto &strips=material(map,vec3(0));
        strips.emissive={5,4.52f,3.89f};
        for(float x:{-2.f,2.f})quad(strips,{x,3.32f,.68f},{.58f,0,0},{0,0,3.3f});
        door=int(map.batches.size());
        box(material(map,{.36f,.23f,.139f}),{0,1.31f,-.8f},{2.01f,2.62f,.14f});
        panel=int(map.batches.size());
        auto &screen=material(map,vec3(0));
        screen.emissive={12,.52f,.18f};
        quad(screen,{0,1.38f,-2.61f},{1.9f,0,0},{0,2.7f,0});
#ifndef GAZE_BASELINE
        map.lighting.sun=0;
        map.lighting.ambient=0;
        map.lighting.atmosphere=false;
        map.lighting.emissiveProxies=false;
#endif
    }
    void move(float open,float offset) {
        map.batches[door].transforms[0]=translate(mat4(1),vec3(open*2.14f,0,0));
        map.batches[panel].transforms[0]=translate(mat4(1),vec3(offset,0,0));
    }
    std::vector<Placement> placements() const {
        std::vector<Placement> result;
        for(auto &b:map.batches)result.push_back({b.source,true,b.transforms[0],vec4(1,1,1,0)});
        return result;
    }
#ifndef GAZE_BASELINE
    static gaze::ProbeField grid() {
        return {{-3.025f,.27f,-2.725f},.55f,{12,6,12}};
    }
#endif
};
}

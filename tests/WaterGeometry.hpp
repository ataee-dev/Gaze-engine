#pragma once
#include "MountainBasin.hpp"
namespace {
Batch &liquid(Map &m,bool ocean=false) {
    auto &water=material(m,vec3(1),.072f);
#ifdef GAZE_BASELINE
    water.name="Water";
#else
    m.outdoor=true;
    water.response=Response::Water;
    m.lighting.sun=1;m.lighting.ambient=1;m.lighting.atmosphere=true;
    m.lighting.emissiveProxies=false;
#endif
    const int grid=ocean?388:144;
    for(int j=0;j<=grid;j++)for(int i=0;i<=grid;i++) {
        vec2 st=vec2(i,j)/float(grid),p=2.f*st-1.f;
        if(ocean)p*=16.f+30.f*abs(p)+350.f*glm::pow(abs(p),vec2(8));
        else p*=6.f+24.f*abs(p);
        auto k=uint32_t(water.vertices.size()),s=grid+1u;
        water.vertices.push_back({{p.x,0,-p.y},{0,1,0},st});
        if(i && j)water.indices.insert(water.indices.end(),{k-s-1,k-s,k,k-s-1,k,k-1});
    }
    return water;
}
void rock(Batch &batch,vec3 center,vec3 radii,float seed,int n=15) {
    size_t base=batch.vertices.size();
    sphere(batch,vec3(0),1,n);
    for(size_t i=base;i<batch.vertices.size();i++) {
        auto &v=batch.vertices[i];
        auto q=v.p;
        float f=1.f+.17f*glm::perlin(q*2.f+seed)+.064f*glm::perlin(q*5.f-seed);
        v.p=center+f*radii*glm::sign(q)*glm::pow(abs(q),vec3(.76f));
        v.n=normalize(q/radii);
        v.uv=vec2(v.p.x+.41f*v.p.y,v.p.z+.72f*v.p.y)*.48f;
        v.color=vec4(vec3(.81f+.25f*glm::perlin(q*5.f+seed)),1);
    }
}
Map pool() {
    auto m=scene();
    liquid(m);
    int color=granite(m,false),normal=granite(m,true);
    auto &bed=material(m,{.68f,.61f,.41f},.73f);
    bed.color=color;bed.normal=normal;bed.normalScale=.38f;
    constexpr int grid=148;
    auto height=[](vec2 p) {
        float slope=1.28f-p.x*.53f+p.y*.052f;
        return -std::clamp(slope,.0f,3.8f)+.22f*glm::perlin(p*.64f)+.048f*glm::perlin(p*2.7f)+
               .57f*glm::smoothstep(3.f,5.f,p.x);
    };
    for(int j=0;j<=grid;j++)for(int i=0;i<=grid;i++) {
        vec2 p=vec2(i,j)*.19f-vec2(14.06f,8.f);
        float y=height(p);
        vec3 n=normalize(vec3(y-height(p+vec2(.01f,0)),.01f,height(p+vec2(0,.01f))-y));
        auto k=uint32_t(bed.vertices.size()),s=grid+1u;
        bed.vertices.push_back({{p.x,y,-p.y},n,p*.53f});
        if(i && j)bed.indices.insert(bed.indices.end(),{k-s-1,k-s,k,k-s-1,k,k-1});
    }
    auto &graniteRock=material(m,{.38f,.34f,.286f},.71f);
    graniteRock.color=color;graniteRock.normal=normal;
    float seed=.39f;
    auto rand=[&](){seed=fract(seed*17.637f+.131f);return seed;};
    for(int i=0;i<41;i++) {
        float t=6.2831853f*i/41.f;
        float x=8.f*std::cos(t),z=-1.f+8.5f*std::sin(t);
        float size=.79f+1.93f*rand();
        rock(graniteRock,{x,-.15f-.36f*rand(),z},{size*1.27f,size*(.58f+.73f*rand()),size},float(i));
    }
    for(int i=0;i<64;i++) {
        float x=2.61f+.63f*(rand()-.5f),z=(rand()-.56f)*10.f;
        float size=.08f+.32f*rand();
        rock(graniteRock,{x,height({x,-z}),z},{size,size*.75f,size*.84f},float(i+18),8);
    }
    rock(graniteRock,{-2.95f,-.2f,-1.48f},{1.21f,.95f,1.58f},14.f,26);
    rock(graniteRock,{-2.03f,-.4f,1.28f},{.51f,.69f,.5f},11.f,22);
    auto &pebbles=material(m,{.29f,.31f,.28f},.66f);
    pebbles.color=color;
    for(int i=0;i<340;i++) {
        float x=rand()*6.6f-3.85f,z=rand()*9.f-4.f;
        float radius=.02f+.155f*rand();
        rock(pebbles,{x,height({x,-z}),z},vec3(radius,radius*.58f,radius*.89f),float(i),5);
    }
    auto &marker=material(m,{.8f,.85f,.8f},.26f);
    box(marker,{1.27f,.05f,-1.39f},{.105f,1.94f,.105f});
    auto &bands=material(m,{.75f,.07f,.018f},.32f);
    for(int i=-4;i<=4;i++)box(bands,{1.27f,.2f*i,-1.39f},{.108f,.1f,.108f});
    auto &buoy=material(m,{.94f,.133f,.012f},.25f,.025f);
    sphere(buoy,{-.45f,-.032f,-.4f},.41f,36);
    return m;
}
}

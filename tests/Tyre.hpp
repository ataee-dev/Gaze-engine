#pragma once
#include "SceneKit.hpp"
namespace {
constexpr float tau=6.283185307f;
Batch tyre(int sectors) {
    Batch b;
    b.radius=.432f;
    // Revolve a rounded cross-section with a rim seat, two moulded lines on
    // the sidewall and three circumferential rain channels in the tread.
    const std::vector<vec2> section={
        {.233f,-.084f},{.236f,-.096f},{.248f,-.106f},{.254f,-.107f},{.256f,-.104f},
        {.259f,-.107f},{.276f,-.11f},{.304f,-.116f},{.329f,-.117f},{.348f,-.116f},
        {.35f,-.113f},{.352f,-.116f},{.365f,-.112f},{.38f,-.103f},{.393f,-.094f},
        {.4f,-.083f},{.402f,-.061f},{.391f,-.059f},{.391f,-.052f},{.402f,-.05f},
        {.403f,-.008f},{.39f,-.006f},{.39f,.006f},{.403f,.008f},{.402f,.05f},
        {.391f,.052f},{.391f,.059f},{.402f,.061f},{.4f,.083f},{.393f,.094f},
        {.38f,.103f},{.365f,.112f},{.352f,.116f},{.35f,.113f},{.348f,.116f},
        {.329f,.117f},{.304f,.116f},{.276f,.11f},{.259f,.107f},{.256f,.104f},
        {.254f,.107f},{.248f,.106f},{.236f,.096f},{.233f,.084f},{.28f,.084f},
        {.326f,.085f},{.358f,.075f},{.371f,.057f},{.371f,-.057f},{.358f,-.075f},
        {.326f,-.085f},{.28f,-.084f}};
    uint32_t m=uint32_t(section.size());
    for(int i=0;i<sectors;i++) {
        float a=tau*i/sectors;
        vec3 n(cos(a),sin(a),0);
        for(uint32_t j=0;j<m;j++) {
            auto [radius,z]=std::pair{section[j].x,section[j].y};
            float r=radius;
            if(r>=.393f) {
                float groove=std::fmod(48.f*i/sectors+std::abs(z)*4.3f,1.f);
                r-=.0058f*(1.f-smoothstep(.04f,.16f,std::abs(groove-.5f)));
            }
            vec3 p=r*n+vec3(0,0,z);
            b.vertices.push_back({p,n,{0,0}});
            uint32_t k=i*m+j,t=i*m+(j+1)%m;
            uint32_t a1=((i+1)%sectors)*m+j,b1=((i+1)%sectors)*m+(j+1)%m;
            b.indices.insert(b.indices.end(),{k,a1,t,t,a1,b1});
        }
    }
    return b;
}
void flat(Batch &batch) {
    auto src=std::move(batch.vertices);
    batch.vertices.resize(batch.indices.size());
    for(size_t i=0;i<batch.indices.size();i+=3) {
        auto tri=&batch.vertices[i];
        for(size_t j=0;j<3;j++) {
            tri[j]=src[batch.indices[i+j]];
            batch.indices[i+j]=uint32_t(i+j);
        }
        auto n=normalize(cross(tri[1].p-tri[0].p,tri[2].p-tri[0].p));
        for(size_t j=0;j<3;j++)tri[j].n=n;
    }
}
}

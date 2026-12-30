#pragma once
#include "Display.hpp"
// Procedural diagnostics shared with the unmodified baseline harness.
namespace lab {
inline Batch &material(Map &m,vec3 tint,float rough=.7f,float metal=0) {
    auto &b=m.batches.emplace_back();
    b.tint=tint; b.roughness=rough; b.metallic=metal;
    b.radius=1000; b.source=int(m.batches.size()-1);
    b.transforms.emplace_back(1.f);
    return b;
}
inline void quad(Batch &b,vec3 center,vec3 u,vec3 v) {
    auto n=normalize(cross(u,v));
    auto i=uint32_t(b.vertices.size());
    for(vec2 tc:{vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,1)})
        b.vertices.push_back({center+(tc.x-.5f)*u+(tc.y-.5f)*v,n,tc});
    b.indices.insert(b.indices.end(),{i,i+1,i+2,i,i+2,i+3});
}
inline void box(Batch &b,vec3 center,vec3 size) {
    vec3 x(size.x,0,0),y(0,size.y,0),z(0,0,size.z);
    for(float side:{-1.f,1.f}) {
        quad(b,center+side*x*.5f,side*y,z);
        quad(b,center+side*y*.5f,side*z,x);
        quad(b,center+side*z*.5f,side*x,y);
    }
}
inline void sphere(Batch &b,vec3 center,float radius,int n=64) {
    for(int j=0;j<=n;++j) for(int i=0;i<=2*n;++i) {
        vec2 uv(float(i)/(2*n),float(j)/n);
        auto p=uv*vec2(6.2831853f,3.14159265f);
        vec3 normal(cos(p.x)*sin(p.y),cos(p.y),sin(p.x)*sin(p.y));
        auto k=uint32_t(b.vertices.size()),s=uint32_t(2*n+1);
        b.vertices.push_back({center+radius*normal,normal,uv});
        if(i && j) b.indices.insert(b.indices.end(),{k-s-1,k-s,k,k-s-1,k,k-1});
    }
}
inline Camera camera(vec3 eye,vec3 target,float fov) {
    Camera c{eye,target,fov};
    c.graphics.ao=0; c.graphics.taa=false; c.graphics.vignette=0; c.graphics.sharpen=0;
    c.grade.bloom=0;
    return c;
}
inline Map scene() {
    Map m("tests/photometry/fixture.gltf");
    m.batches.clear();
#ifndef GAZE_BASELINE
    m.lighting.lights.clear();
    m.lighting.profiles.clear();
#endif
    return m;
}
}

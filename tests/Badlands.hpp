#pragma once
#include "SceneKit.hpp"
#include <random>
#include <vector>
#ifndef GAZE_BASELINE
#include "ClusterArchive.hpp"
#endif
namespace wash {
#ifdef GAZE_BASELINE
struct Mesh {std::vector<Vertex> vertices;std::vector<uint32_t> indices;};
struct Pair {Mesh base,detail;float error;};
#else
using Mesh=gaze::ClusterGeometry;
using Pair=gaze::ClusterPage;
#endif
constexpr float pi=3.14159265359f;
inline float axis(float z) { return 1.68f*std::sin(.187f*z)+1.2f*std::sin(.33f*z); }
inline float ground(float x,float z) {
    auto u=x-axis(z);
    return .017f*(-z)+.64f*std::sin(.117f*z)+.27f*std::sin(.42f*x+.129f*z)
           +.028f*std::sin(2.84f*x+1.6f*z)+.27f*std::max(0.f,std::abs(u)-1.4f);
}
inline float shape(float x,float exponent){return std::copysign(std::pow(std::abs(x),exponent),x);}
inline Pair stone(vec3 p,vec3 size,vec3 pigment,float phase,float round) {
    Pair page;
    auto &mesh=page.detail;
    auto &base=page.base;
    // A closed weathered block. Keep poles and wrap positions exactly equal.
    for(int y=0;y<=8;y++)for(int x=0;x<=16;x++) {
        float a=(x%16)*pi*.125f,b=y*pi*.125f;
        float angle=a+phase;
        float f=y==0 || y==8?0.f:shape(std::sin(b),round);
        float h=shape(std::cos(b),round);
        float ridge=.94f+.072f*std::sin(5*angle+.73f*y)+.058f*std::sin(angle*3.1f-y)
                   +.039f*std::cos(angle*7+y*2.f)+.066f*std::sin(y*4.6f+phase);
        float u=f*ridge*shape(std::cos(a),round),v=f*ridge*shape(std::sin(a),round);
        float layer=h+.068f*u-.082f*v+.038f*f*std::cos(angle*4.f+y);
        vec3 local(u*size.x,layer*size.y,v*size.z);
        vec3 world=p+vec3(local.x*cos(phase)-local.z*sin(phase),local.y,
                          local.x*sin(phase)+local.z*cos(phase));
        float vein=.87f+.09f*std::sin(phase+y*2.35f)+.04f*std::cos(y*3.33f-phase);
        auto uv=vec2(x/16.f*(size.x+size.z)*.98f,y/8.f*(size.y+.3f)*1.12f);
        mesh.vertices.push_back({world,{},uv,{},vec4(pigment*vein,1)});
    }
    auto stitch=[](Mesh &m,int n) {
        for(int y=0;y<n;y++)for(int x=0;x<2*n;x++) {
            uint32_t i=y*(2*n+1)+x,k=i+2*n+1;
            if(y)m.indices.insert(m.indices.end(),{i,i+1,k});
            if(y<n-1)m.indices.insert(m.indices.end(),{i+1,k+1,k});
        }
    };
    stitch(mesh,8);
    auto point=[](int i){return (i<17 || i>=136)?i/17*17:(i%17==16?i-16:i);};
    for(size_t t=0;t<mesh.indices.size();t+=3) {
        auto tri=mesh.indices.data()+t;
        auto at=[&](int i){return mesh.vertices[tri[i]].p;};
        auto n=cross(at(1)-at(0),at(2)-at(0));
        for(int i=0;i<3;i++)mesh.vertices[point(tri[i])].n+=n;
    }
    for(int i=0;i<153;i++) {
        auto &v=mesh.vertices[i];
        v.n=normalize(mesh.vertices[point(i)].n);
        if((i%17)%2==0 && (i/17)%2==0)base.vertices.push_back(v);
    }
    stitch(base,4);
    // The finer triangulation subdivides each coarse parametric triangle.
    // Every new sample lies on the midpoint of a base edge or diagonal.
    page.error=0;
    for(int y=0;y<=8;y++)for(int x=0;x<=16;x++) {
        auto at=[&](int i,int j){return mesh.vertices[j*17+i].p;};
        auto mid=.5f*(at(x-x%2,y+y%2)+at(x+x%2,y-y%2));
        page.error=std::max(page.error,distance(at(x,y),mid));
    }
    return page;
}
inline std::vector<Pair> generate() {
    std::mt19937 rng(21759);
    auto r=[&](){return float(rng()>>8)/16777216.f;};
    std::vector<Pair> pages;
    auto add=[&](float x,float z,float y,vec3 size,float q) {
        float tone=.58f+.63f*r(),iron=.64f+.37f*r();
        auto pigment=tone*vec3(1,.58f*iron,.345f*iron);
        float phase=pi*2*r();
        pages.push_back(stone({x,ground(x,z)+y,z},size,pigment,phase,q));
    };
    // Broken towers and bands of receding sandstone along a dry riverbed.
    for(int side:{-1,1})for(int i=0;i<96;i++) {
        float z=13.f-1.08f*i,x=axis(z)+side*(6.73f+2.6f*std::sin(.154f*z)+1.9f*r());
        float top=1.36f+7.82f*std::pow(r(),2.f)+2.21f*std::sin(.305f*z);
        if(i%13==3)top+=5.84f;
        float step=.54f+1.13f*r(),width=1.55f+1.28f*r();
        for(float h=-.13f;h<top;h+=step) {
            float s=width*(1.f-.36f*h/top)*(.86f+.27f*r());
            float q=.34f+.22f*r();
            add(x+side*.046f*h,z,h,{s,step*(.62f+.18f*r()),s*.91f},q);
        }
    }
    for(int i=0;i<4700;i++) {
        float z=14.f-96*r();
        float d=r(),x=axis(z)+(i%2?-1:1)*(.73f+14.5f*d*d);
        float s=.029f+(.14f+.75f*smoothstep(.03f,.63f,d))*std::pow(r(),2.78f);
        float h=s*(.39f+.63f*r());
        float q=.49f+.39f*r();
        add(x,z,h*.32f,{s,h,s*(.57f+.74f*r())},q);
    }
    return pages;
}
inline Map scene(const fs::path &asset) {
    auto m=Map(asset);m.batches.clear();
#ifndef GAZE_BASELINE
    m.outdoor=true;
#endif
    auto &b=lab::material(m,{.97f,.61f,.41f},.84f);
    b.color=4;b.normal=5;b.normalScale=.86f;
    const int nx=160,nz=336;
    for(int i=0;i<=nz;i++)for(int j=0;j<=nx;j++) {
        float x=(j-nx/2)*.345f,z=22-i*.345f;
        auto n=normalize(vec3(ground(x-.07f,z)-ground(x+.07f,z),.14f,
                              ground(x,z-.07f)-ground(x,z+.07f)));
        float tint=.84f+.18f*std::sin(.72f*z+.535f*x)+.075f*std::sin(2.3f*x-.97f*z);
        b.vertices.push_back({{x,ground(x,z),z},n,{x*.39f,z*.39f},{},vec4(vec3(tint),1)});
        uint32_t k=uint32_t(b.vertices.size()-1),a=k-(nx+1);
        if(i && j)b.indices.insert(b.indices.end(),{a-1,a,k,k,k-1,a-1});
    }
    return m;
}
inline void finish(Batch &b) {
    b.source=1;
    b.tint={1.16f,1.08f,1.03f};b.roughness=.81f;
    b.color=8;b.normal=9;b.normalScale=.76f;
}
inline void dense(Map &m,const std::vector<Pair> &pages) {
    auto &b=lab::material(m,vec3(1));
    finish(b);
    for(const auto &pair:pages) {
        auto &g=pair.detail;
        auto first=uint32_t(b.vertices.size());
        for(auto j:g.indices)b.indices.push_back(first+j);
        b.vertices.insert(b.vertices.end(),g.vertices.begin(),g.vertices.end());
    }
}
}

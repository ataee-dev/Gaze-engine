#include "SceneKit.hpp"
#include <fstream>
using namespace lab;
namespace {
constexpr int w=640,h=360;
using Frame=std::vector<uint8_t>;
Frame capture(const fs::path &out,std::string name,bool bake,bool crush,bool motion=false) {
    auto m=scene();
    m.lighting.sun=1;m.lighting.ambient=.15f;m.lighting.atmosphere=false;
    auto &ground=material(m,{.55f,.52f,.49f},.84f);
    quad(ground,{0,0,0},{26,0,0},{0,0,-26});
    auto &part=material(m,{.49f,.107f,.035f},.31f,.29f);
    // Right front panel. All vertices lie within the impact mask.
    box(part,{1.14f,.88f,-1.23f},{.21f,1.66f,1.04f});
    box(part,{.91f,1.35f,-1.74f},{.51f,.20f,.22f});
    constexpr float tag=-1.68f;
    if(bake)for(auto &v:part.vertices) {
        float mask=smoothstep(.22f,.96f,v.p.x)*smoothstep(-1.6f,.6f,-v.p.z);
        v.p-=fract(-tag)*mask*vec3(.85f+.22f*std::sin(-v.p.z*16.f+v.p.y*26.f),0,-.34f);
    }
    Settings settings{false,true,2,true};
    auto r=createOpenGL(m,settings);
    Atmosphere state;
    state.sun=normalize(vec3(-.69f,.57f,-.41f));
    r->atmosphere(state);
    auto c=camera({3.7f,2.85f,4.24f},{1,.35f,-.82f},46);
    c.graphics.sunFilter=2;
    auto place=[&](bool hit) {
        r->sync({{0,true,mat4(1),{1,1,1,0},1},{1,true,mat4(1),{1,1,1,hit?tag:0.f},2}});
    };
    if(motion) {
        c.graphics.antialias=4;
        c.graphics.temporalDebug=1;
        // All three velocity views share the same final pose and camera.
        // Only the impact frame starts with the undamaged mesh.
        place(crush && name!="impact-motion");
        r->draw(c,w,h,0);
    }
    place(crush);
    r->draw(c,w,h,motion?.04f:0.f);
    r->save(out/(name+".png"));
    Frame buffer(w*h*4);
    glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(buffer.size()),buffer.data());
    return buffer;
}
int changed(const Frame &a,const Frame &b) {
    int count=0;
    for(int i=0;i<w*h;i++) {
        int error=0;
        for(int k=0;k<3;k++)error+=std::abs(int(a[4*i+k])-b[4*i+k]);
        count+=error>6;
    }
    return count;
}
}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path out(argv[1]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto before=capture(out,"before",false,false);
    auto shader=capture(out,"deformed",false,true);
    auto reference=capture(out,"precomputed",true,false);
    int delta=changed(before,shader),error=changed(reference,shader);
    std::ofstream(out/"impact.csv")<<"changed_pixels,disagreement_pixels\n"<<delta<<','<<error<<'\n';
    if(delta<500 || error>w*h/1500)throw std::runtime_error("Mismatched caster and surface");
    auto moving=capture(out,"impact-motion",false,true,true);
    auto held=capture(out,"held-motion",false,true,true);
    auto fixed=capture(out,"baked-motion",true,false,true);
    int affected=changed(moving,held),residual=changed(held,fixed);
    std::ofstream(out/"velocity.csv")<<"changed_pixels,residual_pixels\n"<<affected<<','<<residual<<'\n';
    if(affected<500 || residual>w*h/1500)throw std::runtime_error("Deformation history mismatch");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

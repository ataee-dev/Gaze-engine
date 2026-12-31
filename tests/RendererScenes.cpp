#include "SceneKit.hpp"
#include <fstream>
#include <iomanip>
using namespace lab;
namespace {
void gallery(Map &m) {
    auto &wall=material(m,{.55f,.53f,.5f});
    quad(wall,{0,2,-1},{10,0,0},{0,5,0});
    for(float side:{-1.f,1.f})
        quad(wall,{side*3.2f,2,2},{0,0,side*6},{0,5,0});
    quad(wall,{0,3.55,2},{7,0,0},{0,0,6});
    auto &grout=material(m,vec3(.07f));
    quad(grout,{0,-.01,2},{0,0,8},{8,0,0});
    for(int k=0;k<2;k++) {
        auto &tiles=material(m,vec3(k?.23f:.26f),.34f);
        for(int i=-4;i<4;i++) for(int j=0;j<8;j++)
            if(((i+j+4)%2)==k) quad(tiles,{.8f*i+.4f,0,.8f*j-.6f},{0,0,.796f},{.796f,0,0});
    }
    for(float x:{-1.85f,0.f,1.85f}) {
        auto &base=material(m,vec3(.28f),.52f);
        box(base,{x,.19f,.15f},{.98f,.38f,.98f});
        box(base,{x,.435f,.15f},{1,.085f,1});
        auto &trim=material(m,{.43f,.28f,.12f},.35f,.83f);
        box(trim,{x,.385f,.15f},{.97f,.018f,.97f});
        auto &ball=x==0 ? material(m,{.77f,.47f,.23f},.32f,1) :
                   x>0 ? material(m,vec3(.71f),.26f,1) : material(m,vec3(.5f),.67f);
        sphere(ball,{x,.8975f,.15f},.42f);
        auto &fixture=material(m,vec3(.1f),.34f,.65f);
        box(fixture,{x,3.16f,-.5f},{.045f,.8f,.045f});
        box(fixture,{x,2.77f,-.5f},{.29f,.19f,.29f});
        auto &lens=material(m,vec3(.83f));
        box(lens,{x,2.67f,-.5f},{.25f,.015f,.25f});
    }
}
#ifndef GAZE_BASELINE
gaze::Lighting studio(const std::string &name) {
    using namespace gaze;
    Lighting rig;
    rig.atmosphere=false; rig.emissiveProxies=false; rig.sun=0; rig.ambient=.15f;
    if(name=="ies") rig.profiles.push_back(Photometry::load("tests/photometry/wash.ies"));
    for(float x:{-1.85f,0.f,1.85f}) {
        Light l;
        l.position={x,2.64f,-.5f};
        l.direction={0,-1,0};
        l.color=x<0?vec3(1,.58,.29):x>0?vec3(.54,.77,1):vec3(1,.89,.73);
        l.intensity=15;
        if(name=="ies") {l.profile=0; l.intensity=.68f;}
        if(name=="spot") {l.type=LightType::Spot; l.inner=.21f; l.outer=.7f; l.intensity=50;}
        if(name=="rect") {
            l.type=LightType::Rectangle;
            l.position={x,2.58f,1.f}; l.size={1.42f,.74f}; l.intensity=15.f;
        }
        if(name.starts_with("lux")) {
            l.type=LightType::Directional;
            l.direction={.3f,-.7f,-.8f}; l.color=vec3(1);
            l.intensity=std::stof(name.substr(3));
            rig.lights.push_back(l);
            break;
        }
        rig.lights.push_back(l);
    }
    return rig;
}
#endif
}
int main(int argc,char **argv) try {
    if(argc<4) throw std::runtime_error("Expected output-directory width height [case]");
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    bool room=argc>4 && std::string(argv[4])=="room";
    auto m=room?Map("tests/photometry/room.gltf"):scene();
    if(!room) gallery(m);
#ifndef GAZE_BASELINE
    if(room) {
        if(argc!=6)throw std::runtime_error("Specify the baked GLM2 file");
        gaze::install(m,gaze::Lightmap::read(argv[5],m));
    }
#endif
    auto c=room?camera({0,2,8.6f},{0,2,0},37.5f):camera({0,1.68f,5.75f},{0,1.56f,0},33);
    c.grade.exposure=room?-1.35f:-1.75f;
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream metrics(out/"samples.csv");
    metrics<<"case,width,height,draws,triangles,wall_ms,center_R,center_G,center_B\n";
    auto capture=[&](std::string name) {
        auto begin=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        std::cout<<name<<" "<<ms<<" ms"<<std::endl;
        metrics<<name<<','<<w<<','<<h<<','<<stats.draws<<','<<stats.triangles<<','<<ms;
#ifndef GAZE_BASELINE
        auto pixel=r->readRadiance(w/2,h/2);
        metrics<<','<<pixel.r<<','<<pixel.g<<','<<pixel.b;
#else
        metrics<<",,,";
#endif
        metrics<<'\n';
        r->save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    if(room) {
        c.graphics.indirectDiffuse=false;
        capture("direct");
        c.graphics.indirectDiffuse=true;
        capture("combined");
        c.graphics.directLights=false;
        capture("indirect");
        return 0;
    }
    c.graphics.areaSamples=8;
    for(std::string name:{"off","point","spot","rect","ies","lux1","lux4","lux16"}) {
        if(argc>4 && name!=argv[4])continue;
        c.graphics.directLights=name!="off";
        r->lighting(studio(name));
        capture(name);
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

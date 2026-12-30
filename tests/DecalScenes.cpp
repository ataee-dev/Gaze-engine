#include "Tyre.hpp"
#include "WorkshopMarks.hpp"
#include <fstream>
using namespace lab;
namespace {
void finish(Batch &batch,vec3 p,vec3 size,vec3 tint) {
    auto base=batch.vertices.size();
    box(batch,p,size);
    for(size_t i=base;i<batch.vertices.size();i++) {
        auto &v=batch.vertices[i];
        vec2 st=abs(v.n.y)>.5f?vec2(v.p.x,-v.p.z):abs(v.n.z)>.5f?vec2(v.p.x,v.p.y):vec2(v.p.z,v.p.y);
        v.uv=st*.63f;
        v.color={tint,1};
    }
}
Map garage(const fs::path &asset) {
    Map m(asset);
    m.batches.clear();
    std::mt19937 rng(4828);
    auto random=[&](){return float(rng()%65536)/65536.f;};
    auto &asphalt=material(m,vec3(.69f),.86f);
    int road=asphalt.source;
    asphalt.color=0;asphalt.normal=1;
#ifdef GAZE_BASELINE
    asphalt.name="Asphalt";
#else
    m.outdoor=true;
    asphalt.response=Response::Road;
#endif
    quad(asphalt,{0,0,6},{46,0,0},{0,0,-13});
    for(auto &v:asphalt.vertices)v.uv={v.p.z+.29f,-v.p.x};
    auto &stone=material(m,{.65,.6,.54},.85f);
    stone.color=8;stone.normal=9;stone.normalScale=.7f;
    int pave=stone.source;
    for(int i=-18;i<18;i++)for(int j=0;j<2;j++)
        finish(stone,{i*.78f,.075f,.381f+j*.755f},{.775f,.205f,.749f},vec3(.72f+.27f*random()));
    auto &curb=material(m,{.81,.74,.66},.84f);
    curb.color=8;curb.normal=9;
    int kerb=curb.source;
    for(int i=-18;i<18;i++)
        finish(curb,{i*.81f,.088f,1.61f},{.802f,.23f,.192f},vec3(.77f+.21f*random()));
    auto &mortar=material(m,vec3(.076f,.068f,.061f),.92f);
    box(mortar,{0,3,-.17f},{24,6,.29f});
    auto &blocks=material(m,{.73f,.6f,.49f},.84f);
    blocks.color=8;blocks.normal=9;blocks.normalScale=.62f;
    int wall=blocks.source;
    for(int j=0;j<26;j++)for(int i=-19;i<19;i++) {
        vec3 p{.538f*i+.269f*(j%2),.28f+.207f*j,-.036f+.015f*random()};
        float v=.56f+.43f*random();
        finish(blocks,p,{.527f,.195f,.115f},{v,v*(.88f+.12f*random()),v*.85f});
    }
    auto &paint=material(m,{.068f,.146f,.158f},.54f,.31f);
    for(int i=0;i<37;i++) {
        float h=.24f+.079f*i;
        box(paint,{3.32f,h,.072f},{2.92f,.075f,.066f});
        box(paint,{3.32f,h+.033f,.11f},{2.92f,.011f,.021f});
    }
    auto &iron=material(m,{.04f,.05f,.057f},.48f,.65f);
    for(float x:{-3.63f,1.76f,4.87f}) {
        box(iron,{x,1.65f,.14f},{.16f,3.24f,.27f});
        for(int j=0;j<7;j++)box(iron,{x,.42f+.432f*j,.15f},{.19f,.065f,.29f});
    }
    box(iron,{1,3.18f,.31f},{13,.15f,.96f});
    for(int j=0;j<5;j++)box(iron,{-3.63f,1.71f+.084f*j,.175f},{11.2f,.028f,.05f});
    for(float x:{-2.67f,1.24f}) {
        box(iron,{x,2.52f,.132f},{.06f,.36f,.25f});
        box(iron,{x,2.63f,.321f},{.41f,.105f,.359f});
    }
    auto &glow=material(m,{1,.8,.55},.27f);
    glow.emissive={5.5f,2.7f,.84f};
    for(float x:{-2.67f,1.24f}) {
        box(glow,{x,2.541f,.329f},{.31f,.079f,.255f});
#ifndef GAZE_BASELINE
        auto &bulb=m.lighting.lights.emplace_back();
        bulb.color={1,.49f,.193f};bulb.position={x,2.43f,.39f};bulb.intensity=.97f;bulb.range=3.33f;
#endif
    }
    auto &debris=material(m,{.71f,.64f,.51f},.9f);
    debris.color=4;debris.normal=5;
    for(int i=0;i<330;i++) {
        float x=-4+8*random(),z=i%2?.17f+.29f*random():1.77f+.25f*random();
        float s=.013f+pow(random(),3.f)*.082f;
        finish(debris,{x,z<1?.18f:0,z},{1.34f*s,.65f*s,s},vec3(.52f+.42f*random()));
    }
    auto shell=tyre(144);
    flat(shell);
    shell.tint={.034f,.036f,.039f};shell.roughness=.69f;
    shell.source=int(m.batches.size());
    for(int i=0;i<4;i++) {
        auto model=translate(mat4(1),vec3(-2.39f+.05f*sin(i*1.29f),.295f+.231f*i,.82f));
        shell.transforms.push_back(rotate(model,1.570796f,vec3(1,0,0)));
    }
    shell.transforms.push_back(rotate(translate(mat4(1),vec3(-1.51f,.597f,.33f)),-.24f,vec3(1,0,0)));
    m.batches.push_back(std::move(shell));
#ifndef GAZE_BASELINE
    repair::project(m,wall,kerb,pave,road);
#endif
    return m;
}
}
int main(int argc,char **argv)try {
    if(argc!=5)return 2;
    fs::path out(argv[1]);fs::create_directories(out);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    Display display;display.start(w,h,true);
    auto map=garage(argv[4]);
    auto r=createOpenGL(map,{false,true,2});
    std::ofstream log(out/"garage.csv");
    log<<"case,triangles,draws,projectors,bytes,wall_ms\n";
    auto capture=[&](Camera c,const std::string &key,bool enabled,bool wet,int debug=0) {
        c.sky.hour=15.4f;c.grade.exposure=-.87f;
        Atmosphere weather;weather.sun=sunAt(c.sky.hour);weather.car={0,0,-14};
        weather.heading={1,0,0};weather.wet=wet?.91f:0;
        r->atmosphere(weather);
#ifndef GAZE_BASELINE
        c.graphics.decals=enabled;c.graphics.decalDebug=debug;
        c.graphics.sunFilter=2;c.graphics.antialias=1;
        c.graphics.hybridRoad=true;c.graphics.planarRoad=true;
#endif
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,.7f);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        size_t count=0,bytes=0;
#ifndef GAZE_BASELINE
        count=stats.decalCount;bytes=stats.decalBytes;
        if((enabled?map.decals.size():0)!=count || !bytes)throw std::runtime_error("Decal resources");
#endif
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Garage OpenGL error");
        log<<key<<','<<stats.triangles<<','<<stats.draws<<','<<count<<','<<bytes<<','<<elapsed<<std::endl;
        r->save(out/(key+".png"));
    };
    for(int i=0;i<3;i++) {
        auto c=i==0?camera({1.82f,1.38f,5.75f},{-.29f,1.06f,.16f},38):
                    camera({-1.37f,1.39f,5.04f},{.17f,.07f,2.36f},43);
        std::string view=i==0?"wall":i==1?"road":"wet";
#ifdef GAZE_BASELINE
        capture(c,view+"-original",false,i==2);
#else
        capture(c,view+"-off",false,i==2);
        capture(c,view+"-on",true,i==2);
        if(!i) {
            capture(c,"mask",true,false,1);
            capture(c,"normals",true,false,2);
            capture(c,"wall-repeat",false,false);
        } else capture(c,view+"-material",true,i==2,3);
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

#include "SceneKit.hpp"
#include <fstream>
using namespace lab;
namespace {
Map gallery() {
    auto m=scene();
    auto &wall=material(m,{.53,.48,.42},.81f);
    quad(wall,{0,0,0},{16,0,0},{0,0,-18});
    quad(wall,{0,2.4,-3.3},{16,0,0},{0,4.8,0});
    for(float side:{-1.f,1.f})quad(wall,{side*4.9f,2.4,0},{0,0,side*12},{0,4.8,0});
    auto &wood=material(m,{.235,.097,.04},.46f);
    for(int k=0;k<15;++k) {
        float x=(k-7)*.644f;
        box(wood,{x,1.42f,-3.18f},{.071f,2.84f,.12f});
        box(wood,{x,2.68f,-3.11f},{.6f,.054f,.084f});
    }
    auto &base=material(m,{.124,.142,.16},.46f);
    box(base,{0,.142f,-3.f},{9.77f,.284f,.59f});
    for(int i=-1;i<=1;++i) {
        float x=i*2.35f;
        box(base,{x,.074f,0},{1.25f,.148f,1.25f});
        box(base,{x,.483f,0},{.85f,.68f,.85f});
        box(base,{x,.858f,0},{1.07f,.07f,1.07f});
    }
    auto &trim=material(m,{.74,.365,.095},.32f,.74f);
    for(int i=-1;i<=1;++i) {
        float x=i*2.35f;
        box(trim,{x,.779f,0},{.86f,.04f,.86f});
        box(trim,{x,.146f,0},{1.26f,.025f,1.26f});
    }
    sphere(trim,{0,1.345f,0},.45f,32);
    auto &white=material(m,{.82,.8,.71},.31f);
    for(int i=0;i<5;++i) {
        float h=.9f-.118f*i;
        box(white,{-2.71f+.18f*i,.893f+h*.5f,0},{.131f,h,.47f});
    }
    for(int i=0;i<7;++i) {
        size_t first=white.vertices.size();
        box(white,{0,0,0},{.746f,.095f,.583f});
        auto rot=mat3(glm::rotate(mat4(1),float(i)*.304f,vec3(0,1,0)));
        for(size_t j=first;j<white.vertices.size();++j) {
            auto &v=white.vertices[j];
            v.p=rot*v.p+vec3(2.35f,.941f+.095f*i,0);v.n=rot*v.n;
        }
    }
#ifndef GAZE_BASELINE
    using namespace gaze;
    auto &rig=m.lighting;
    rig.ambient=.055f;
    rig.emissiveProxies=false;
    auto source=[&](LightType type,vec3 p,vec3 target,vec3 color,float intensity,float range) {
        Light l;l.type=type;l.position=p;l.direction=normalize(target-p);l.color=color;
        l.right=normalize(cross(l.direction,vec3(0,0,1)));
        l.intensity=intensity;l.range=range;l.inner=.435f;l.outer=.652f;l.size={1.04f,.65f};
        rig.lights.push_back(l);
    };
    source(LightType::Spot,{-3.55,3.54,-1.7},{-2.35,.72,0},{1,.55,.24},26,7);
    source(LightType::Point,{-.66,2.53,-1.27},{0,0,0},{.33,.68,1},10,4.5);
    source(LightType::Rectangle,{3.4,3.13,-1.62},{2.35,.6,0},{1,.81,.62},27,6.6);
    source(LightType::Point,{0,2.7,3.75},{0,0,0},{.5,.65,1},4,7);
    for(int k=0;k<14;++k) {
        float x=(k-6.5f)*.644f;
        source(LightType::Spot,{x,2.61,-2.62},{x,1.1,-3.29},{1,.58,.29},1.7,2.48);
        rig.lights.back().inner=.13f;rig.lights.back().outer=.33f;
    }
#endif
    return m;
}
#ifndef GAZE_BASELINE
void isolation(fs::path out,int w,int h) {
    using namespace gaze;
    auto m=scene();
    quad(material(m,vec3(.75)),{0,0,0},{14,0,0},{0,0,-14});
    auto &card=material(m,vec3(.4));
    card.materialId=8;
    quad(card,{0,1,-1},{2,0,0},{0,0,-1});
    for(auto &v:card.vertices)v.color.a=v.uv.x;
    Light l;l.position={0,3,-3};l.direction=normalize(vec3(0,-1,1));
    l.intensity=58;l.inner=.47f;l.outer=.72f;l.size={.62f,.35f};
    m.lighting.lights.push_back(l);
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,2,4},{0,0,0},42);
    c.graphics.localShadows=true;c.graphics.softLocalShadows=false;
    auto edit=MaterialEdit::from(card);
    std::ofstream log(out/"coverage.csv");
    log<<"case,left,right,faces\n";
    for(auto [type,name]:{std::pair{LightType::Spot,"spot"},std::pair{LightType::Point,"point"},
                         std::pair{LightType::Rectangle,"area"}}) {
        auto &source=m.lighting.lights.front();
        source.type=type;source.intensity=type==LightType::Rectangle?265:58;
        r->lighting(m.lighting);
        auto draw=[&](std::string mode,AlphaMode alpha) {
            edit.mode=alpha;edit.alpha=alpha==AlphaMode::Blend?.25f:1.f;
            r->materials({edit});
            auto stats=r->draw(c,w,h,0);
            std::string file=std::string(name)+"-"+mode;
            r->save(out/(file+".png"));
            float a=r->readRadiance(w/2-h/6,h/2).r,b=r->readRadiance(w/2+h/6,h/2).r;
            std::cout<<file<<" "<<a<<" "<<b<<std::endl;
            log<<file<<','<<a<<','<<b<<','<<stats.localFaces<<std::endl;
            return vec2(a,b);
        };
        auto solid=draw("solid",AlphaMode::Opaque);
        auto cutout=draw("mask",AlphaMode::Mask);
        auto transparent=draw("blend",AlphaMode::Blend);
        if(solid.x>.001f || solid.y>.001f || cutout.x<.2f || cutout.y>.001f ||
           transparent.y<.2f || abs(transparent.x-cutout.x)>.001f)
            throw std::runtime_error("Incorrect light or alpha visibility");
    }
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto m=gallery();
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({.42f,2.91f,7.56f},{0,.83f,-.2f},34);
    c.grade.exposure=.12f;
#ifdef GAZE_BASELINE
    r->draw(c,w,h,0);r->save(out/"baseline.png");
#else
    std::ofstream log(out/"shadows.csv");
    log<<"case,wall_ms,lights,faces,tiles,side,overflow,bytes,clusters\n";
    auto capture=[&](std::string name) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<" "<<elapsed<<" ms "<<stats.localFaces<<" faces"<<std::endl;
        log<<name<<','<<elapsed<<','<<stats.lights<<','<<stats.localFaces<<','<<stats.localTiles<<','
           <<stats.localSide<<','<<stats.localOverflow<<','<<stats.localShadowBytes<<','<<stats.clusterCells<<std::endl;
        r->save(out/(name+".png"));
        if((name=="filtered" && (stats.localFaces!=33 || stats.localTiles!=15 || !stats.clusterCells)) ||
           (name=="medium" && (stats.localOverflow!=12 || stats.localFaces!=16)) ||
           (name=="low" && stats.localShadowBytes))
            throw std::runtime_error("Shadow allocation mismatch");
    };
    auto &g=c.graphics;
    capture("off");
    g.localShadows=true;g.softLocalShadows=false;capture("hard");
    g.softLocalShadows=true;capture("filtered");
    if(w<1000) {
        r->saveLocalShadows(out);
        g.clustered=false;capture("exhaustive");
        g.localShadows=false;capture("disabled");
        g.localShadows=true;g.quality=1;capture("medium");
        g.quality=0;capture("low");
        r.reset();
        isolation(out,w,h);
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

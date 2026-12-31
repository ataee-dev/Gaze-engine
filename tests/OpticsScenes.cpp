#include "SceneKit.hpp"
#include <fstream>
using namespace lab;
namespace {
void disc(Batch &b,vec3 center,float radius,float sag,float flute=0) {
    constexpr int n=144,rings=72;
    auto point=[&](float t,float a){
        float r=t*radius*(1+flute*std::cos(16*a));
        return center+vec3(r*std::cos(a),r*std::sin(a),sag*(1-t*t)-.04f*std::pow(t,48.f));
    };
    for(int j=0;j<=rings;++j)for(int i=0;i<=n;++i) {
        float a=i*6.2831853f/n,t=float(j)/rings;
        auto p=point(t,a);
        vec3 u=point(t+.0001f,a)-point(t-.0001f,a);
        vec3 v=point(t,a+.0001f)-point(t,a-.0001f);
        vec3 normal=j?normalize(cross(u,v)):vec3(0,0,1);
        vec3 brush=normalize(cross(vec3(0,1,0),normal));
        auto k=uint32_t(b.vertices.size()),step=uint32_t(n+1);
        b.vertices.push_back({p,normal,vec2(p-center)/radius*.5f+.5f,vec4(brush,1)});
        if(i && j)b.indices.insert(b.indices.end(),{k-step-1,k-1,k,k-step-1,k,k-step});
    }
}
Map studio() {
    auto m=scene();
    auto &wall=material(m,{.035f,.043f,.055f},.84f);
    quad(wall,{0,0,-1.2f},{10,0,0},{0,10,0});
    for(int i=0;i<3;++i) {
        vec3 center{(i-1)*1.47f,.65f,0};
        auto &b=material(m,i==0?vec3(.92f,.62f,.29f):i==1?vec3(.69f,.75f,.82f):vec3(.94f,.45f,.29f),.31f,1);
        disc(b,center,.585f,.18f);
#ifndef GAZE_BASELINE
        b.anisotropy=.81f;b.rotation=.78539816f*i;
#endif
    }
    for(int i=0;i<2;++i) {
        auto &b=material(m,i?vec3(.006f,.065f,.071f):vec3(.19f,.006f,.028f),.8f);
        sphere(b,{(i-1)*1.47f,-.65f,0},.55f);
#ifndef GAZE_BASELINE
        b.sheen=i?vec3(.33f,.92f,.95f):vec3(1,.31f,.42f);
        b.sheenRoughness=i?.65f:.45f;
#endif
    }
    auto &wax=material(m,{.91f,.64f,.38f},.46f);
    disc(wax,{1.47f,-.65f,0},.555f,.09f,.033f);
#ifndef GAZE_BASELINE
    wax.subsurface=.94f;wax.thickness=.025f;
    wax.extinction={17,42,99};wax.diffusionRadius=.063f;
    m.lighting.ambient=.28f;
    auto &key=m.lighting.lights.emplace_back();
    key.type=gaze::LightType::Directional;
    key.direction={.22f,-.29f,-1};key.intensity=1.6f;
    auto &rim=m.lighting.lights.emplace_back();
    rim.type=gaze::LightType::Directional;
    rim.color={.72f,.81f,1};rim.direction={-1,-.28f,.47f};rim.intensity=3.1f;
    auto &spot=m.lighting.lights.emplace_back();
    spot.type=gaze::LightType::Spot;
    spot.position={1.54f,-.58f,-.78f};spot.direction={0,0,1};spot.intensity=5.f;
    spot.inner=.19f;spot.outer=.24f;
#endif
    return m;
}
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto m=studio();
    auto c=camera({0,0,6},{0,0,0},26.f);
    c.grade.exposure=-.15f;
    Settings settings{false,true,2};
    auto r=createOpenGL(m,settings);
    std::ofstream log(out/"optics.csv");
    log<<"case,triangles,wall_ms\n";
    auto capture=[&](std::string name) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<"  "<<ms<<std::endl;
        log<<name<<','<<stats.triangles<<','<<ms<<std::endl;
#ifndef GAZE_BASELINE
        if(c.graphics.fabric!=stats.fabric || (stats.fabric && c.graphics.diffusion!=stats.diffusion))throw std::runtime_error("Optics unsupported");
#endif
        r->save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    c.graphics.fabric=false;
    capture("off");
    c.graphics.fabric=true;
    c.graphics.diffusion=false;
    capture("slab");
    c.graphics.diffusion=true;
    capture("scatter");
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

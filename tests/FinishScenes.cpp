#include "SceneKit.hpp"
#include <fstream>
#include <stb_image_write.h>
using namespace lab;
namespace {
void finish(Batch &b) {
    b.coat=1;
    b.coatRoughness=.145f;
#ifndef GAZE_BASELINE
    b.flakeCoverage=.28f;
    b.flakeSize=.005f;
#endif
}
vec3 bonnet(float x,float z) {
    float q=std::abs(x);
    float shoulder=std::exp(-std::pow((q-.84f)*7.f,2.f));
    return {x,1.015f-.13f*x*x-.095f*z-.061f*z*z+.124f*shoulder-.19f*std::pow(q/1.15f,10.f),z};
}
void panel(Batch &b,float left,float right) {
    constexpr int n=90;
    for(int j=0;j<=n;j++)for(int i=0;i<=n;i++) {
        float s=float(i)/n,t=float(j)/n;
        float x=left+(right-left)*s,z=-1.24f+2.4f*t;
        vec3 u=normalize(bonnet(x+.001f,z)-bonnet(x-.001f,z));
        vec3 v=normalize(bonnet(x,z+.001f)-bonnet(x,z-.001f));
        uint32_t k=uint32_t(b.vertices.size()),step=n+1;
        b.vertices.push_back({bonnet(x,z),normalize(cross(v,u)),{s,t},vec4(u,-1)});
        if(i && j)b.indices.insert(b.indices.end(),{k-step-1,k-1,k,k-step-1,k,k-step});
    }
}
#ifndef GAZE_BASELINE
int coatNormal(Map &m) {
    // Orange-peel variation in the upper varnish only.
    constexpr int n=128;
    std::vector<unsigned char> data(n*n*3);
    for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        float x=i*6.2831853f/n,y=j*6.2831853f/n;
        vec3 a=normalize(vec3(.12f*sin(x*11.f+y*3.f),.1f*cos(y*17.f-x*3.f),1));
        for(int k=0;k<3;++k)data[(j*n+i)*3+k]=static_cast<unsigned char>(127.5f+127.5f*a[k]);
    }
    auto &image=m.images.emplace_back();
    auto append=[](void *dst,void *src,int size) {
        auto &v=static_cast<Image*>(dst)->bytes;
        auto p=static_cast<unsigned char*>(src);
        v.insert(v.end(),p,p+size);
    };
    if(!stbi_write_png_to_func(append,&image,n,n,3,data.data(),n*3))
        throw std::runtime_error("Coat texture");
    return int(m.images.size()-1);
}
#endif
Map studio() {
    Map m=scene();
    auto &body=material(m,{.68f,.016f,.007f},.41f,.61f);
    finish(body);
    panel(body,-.717f,.717f);
    panel(body,-1.15f,-.725f);
    panel(body,.725f,1.15f);
    auto &rim=material(m,{.43f,.008f,.003f},.43f,.5f);
    finish(rim);
    for(int i=0;i<180;i++) {
        float x=(i+.5f)*2.3f/180-1.15f;
        auto a=bonnet(x,1.16f);
        quad(rim,{x,.5f*(a.y+.15f),1.158f},{2.31f/180,0,0},{0,a.y-.16f,0});
        float z=1.16f-i*2.4f/180;
        for(float side:{-1.f,1.f}) {
            float y=bonnet(1.15f,z).y;
            quad(rim,{side*1.15f,.5f*(y+.15f),z},{0,0,-side*2.42f/180},{0,y-.15f,0});
        }
    }
    auto &shadow=material(m,vec3(.012f),.6f);
    box(shadow,{0,.48f,1.17f},{1.31f,.24f,.024f});
    box(shadow,{0,.6f,0},{1.8f,.14f,1.74f});
    for(float side:{-1.f,1.f})box(shadow,{side*.89f,.53f,1.17f},{.408f,.126f,.029f});
    auto &satin=material(m,vec3(.195f),.34f,.78f);
    for(int i=0;i<36;i++)box(satin,{(i-17.5f)*.035f,.48f,1.19f},{.009f,.2f,.02f});
    auto &trim=material(m,vec3(.85f));
    trim.emissive={1.4f,1.53f,1.61f};
    for(float side:{-1.f,1.f})box(trim,{side*.89f,.562f,1.19f},{.36f,.019f,.012f});
    auto &wall=material(m,{.12f,.136f,.15f});
    quad(wall,{0,2,-2.5f},{14,0,0},{0,11,0});
    quad(wall,{0,0,0},{0,0,14},{14,0,0});
    box(wall,{0,.56f,-1.64f},{4,1.12f,.72f});
    for(int i=0;i<4;i++) {
        auto &b=material(m,{.65f,.015f,.005f},.45f,.64f);
        if(i>0)finish(b);
        if(i==2)b.coatRoughness=.33f;
#ifndef GAZE_BASELINE
        if(i==3)b.coatNormalMap=coatNormal(m);
#endif
        sphere(b,{(i-1.5f)*.79f,1.462f,-1.62f},.342f);
    }
#ifndef GAZE_BASELINE
    m.lighting.ambient=.68f;
    gaze::Light fill;
    fill.type=gaze::LightType::Directional;fill.direction={.55f,-.35f,-1.f};fill.intensity=.84f;
    m.lighting.lights.push_back(fill);
    for(float x:{-1.18f,.77f}) {
        auto &l=m.lighting.lights.emplace_back();
        l.type=gaze::LightType::Rectangle;
        l.position={x,3.8f,-2.16f};
        l.direction={0,-1,0};
        l.size={.19f,1.52f};
        l.color=x<0?vec3(.78f,.88f,1):vec3(1,.9f,.77f);
        l.intensity=78.f;
    }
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
    auto c=camera({.62f,2.58f,3.65f},{0,.89f,0},34.f);
    c.grade.exposure=-.52f;
    Settings settings{false,true,2};
#ifndef GAZE_BASELINE
    settings.coating=true;
    c.graphics.areaSamples=8;
    c.graphics.multipleScattering=true;
    c.graphics.flakes=false;
#endif
    auto r=createOpenGL(m,settings);
    std::ofstream log(out/"finish.csv");
    log<<"case,triangles,wall_ms\n";
    auto capture=[&](std::string name) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<"  "<<ms<<std::endl;
        log<<name<<','<<stats.triangles<<','<<ms<<std::endl;
#ifndef GAZE_BASELINE
        if(c.graphics.layeredCoat && !stats.layeredCoat)throw std::runtime_error("Layered coat unsupported");
#endif
        r->save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    c.graphics.layeredCoat=false;
    capture("legacy");
    c.graphics.layeredCoat=true;
    capture("layered");
    c.graphics.flakes=true;
    capture("flakes");
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

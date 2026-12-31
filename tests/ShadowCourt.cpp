#include "SceneKit.hpp"
#include <stb_image_write.h>
#include <fstream>
using namespace lab;
namespace {
void append(void *ptr,void *bytes,int n) {
    auto &dst=static_cast<Image*>(ptr)->bytes;
    auto first=static_cast<unsigned char*>(bytes);
    dst.insert(dst.end(),first,first+n);
}
Map court() {
    auto m=scene();
#ifndef GAZE_BASELINE
    m.lighting.sun=1;m.lighting.ambient=.46f;m.lighting.atmosphere=false;
#endif
    auto &stone=material(m,{.55f,.52f,.451f},.84f);
    quad(stone,{0,0,-88},{180,0,0},{0,0,-218});
    for(int k=0;k<8;++k)
        box(stone,{1.27f,.09f*(k+1),.8f-.42f*k},{4.32f,.18f*(k+1),.42f});
    box(stone,{1.27f,.72f,-5.7f},{4.32f,1.44f,6.7f});
    for(int i=0;i<16;++i) {
        float z=3.72f-i*4.77f;
        for(float side:{-1.f,1.f}) {
            float x=side*3.96f;
            box(stone,{x,.13f,z},{.96f,.26f,.96f});
            box(stone,{x,2.38f,z},{.56f,4.24f,.56f});
            box(stone,{x,4.58f,z},{.83f,.21f,.83f});
        }
    }
    auto &lintel=material(m,{.136f,.09f,.056f},.54f);
    for(float side:{-1.f,1.f})box(lintel,{side*3.96f,4.83f,-32.46f},{.79f,.31f,74.55f});
    auto &copper=material(m,{.53f,.215f,.052f},.32f,.67f);
    for(int i=0;i<8;i++)box(copper,{-2.82f,.24f+i*.064f,2.28f-i*.46f},{.063f,.48f+i*.128f,.063f});
    sphere(copper,{1.25f,2.38f,-4.65f},.94f,28);
    auto &bark=material(m,{.109f,.068f,.058f},.78f);
    for(int i=0;i<104;i++) {
        float x=(i%2?1.f:-1.f)*(7.83f+2.6f*std::sin(i*14.37f));
        float z=2.3f-1.6f*i;
        box(bark,{x,2.7f,z},{.34f,5.4f,.35f});
    }
    auto &leaves=material(m,{.067f,.192f,.106f},.75f);
    for(int i=0;i<104;i++) {
        float x=(i%2?1.f:-1.f)*(7.83f+2.6f*std::sin(i*14.37f));
        float z=2.3f-1.6f*i;
        for(int layer=0;layer<3;layer++) {
            size_t begin=leaves.vertices.size();
            sphere(leaves,{0,0,0},1,5);
            for(size_t j=begin;j<leaves.vertices.size();j++) {
                auto &v=leaves.vertices[j];
                v.p=v.p*vec3(1.59f-.34f*layer,1.98f,1.61f-.3f*layer)+vec3(x,4.47f+layer*1.35f,z);
            }
        }
    }
    auto &slats=material(m,{.19f,.105f,.042f},.56f);
    unsigned char pixels[128*4];
    for(int i=0;i<128;i++) {
        for(int k=0;k<3;k++)pixels[4*i+k]=255;
        pixels[4*i+3]=(i%16<6)?255:0;
    }
    slats.color=int(m.images.size());
    if(!stbi_write_png_to_func(append,&m.images.emplace_back(),128,1,4,pixels,128*4))
        throw std::runtime_error("Slat mask failed");
    slats.cutoff=.5f;
#ifndef GAZE_BASELINE
    slats.alphaMode=gaze::AlphaMode::Mask;
#endif
    quad(slats,{-2.06f,1.65f,-2.36f},{2.5f,0,0},{0,3.3f,0});
    return m;
}
#ifndef GAZE_BASELINE
int edgeWidth(float elevation,const fs::path &out) {
    auto m=scene();
    m.lighting.ambient=0;m.lighting.sun=1;m.lighting.atmosphere=false;
    quad(material(m,vec3(.75f)),{0,0,0},{24,0,0},{0,0,-24});
    vec3 sun=vec3(-.72f,.39f,-.56f)/.39f;
    box(material(m,vec3(.12f)),sun*elevation,{1.64f,.02f,1.8f});
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,3.7f,5.1f},{0,0,0},38);
    c.graphics.sunFilter=2;c.graphics.sunRadius=.024f;
    constexpr int w=800,h=450;
    r->draw(c,w,h,0);
    r->save(out/(elevation>1?"high-blocker.png":"low-blocker.png"));
    std::vector<uint8_t> rgb(w*4);
    glGetTextureSubImage(GLuint(r->preview()),0,0,h/2,0,w,1,1,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(rgb.size()),rgb.data());
    int soft=0;
    for(int i=w/2;i<w-10;i++)soft+=rgb[4*i]>24 && rgb[4*i]<rgb[(w-10)*4]*.96f;
    if(rgb[4*(w/2)]>24 || rgb[(w-10)*4]<120)throw std::runtime_error("Missing cast shadow");
    return soft;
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
    auto m=court();
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({-1.81f,2.42f,9.1f},{.42f,1.13f,-3.4f},52);
    c.grade.exposure=-.44f;
    std::ofstream log(out/"shadows.csv");
    log<<"case,wall_ms,cascade_size,updates,filter\n";
    auto capture=[&](std::string name){
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        int size=0,updates=0,filter=0;
#ifndef GAZE_BASELINE
        size=stats.shadowResolution;updates=stats.shadowUpdates;filter=stats.shadowFilter;
        if(filter && size!=1536)throw std::runtime_error("Missing high cascades");
        if(name=="reuse" && updates!=0)throw std::runtime_error("Unnecessary re-render");
#endif
        log<<name<<','<<ms<<','<<size<<','<<updates<<','<<filter<<std::endl;
        std::cout<<name<<"  "<<ms<<" ms  updates "<<updates<<std::endl;
        r->save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    capture("preset");
    c.graphics.sunFilter=1;
    capture("hard");
    c.graphics.sunFilter=2;
    capture("sun");
    c.graphics.sunRadius=.026f;
    capture("wide");
    c.graphics.shadowDebug=true;
    capture("splits");
    c.graphics.shadowDebug=false;
    if(w<1000) {
        capture("reuse");
        for(int i=0;i<=24;i++) {
            float k=.5f-.5f*std::cos(i*6.283185307f/24);
            c.eye={-1.81f+1.81f*smoothstep(0.f,.35f,k),2.42f+.58f*k,9.1f-29.f*k};
            c.target=c.eye+vec3(2.23f,-1.29f,-12.5f);
            capture("f"+std::to_string(100+i));
        }
        int near=edgeWidth(.36f,out),far=edgeWidth(3.2f,out);
        std::ofstream(out/"penumbra.csv")<<"height_m,soft_pixels\n0.36,"<<near<<"\n3.20,"<<far<<'\n';
        if(far<=near+3)throw std::runtime_error("Shadow did not soften with separation");
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

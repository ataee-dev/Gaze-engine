#include "SceneKit.hpp"
#include <fstream>
#include <chrono>
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
void cylinder(Batch &b,vec3 p,float r,float length,int steps=96) {
    for(int i=0;i<steps;i++) {
        float a=(i+.5f)*6.2831853f/steps;
        vec3 n(cos(a),sin(a),0),u(-n.y,n.x,0);
        quad(b,p+r*n,u*2.f*r*std::tan(3.14159265f/steps),{0,0,length});
        auto k=uint32_t(b.vertices.size());
        for(float t:{-1.f,1.f,0.f}) {
            auto v=t==0.f?vec3(0):r*n+t*u*r*std::tan(3.14159265f/steps);
            b.vertices.push_back({p+v+vec3(0,0,.5f*length),{0,0,1},{0,0}});
        }
        b.indices.insert(b.indices.end(),{k,k+1,k+2});
    }
}
void tube(Batch &b,vec2 a,vec2 c,float r=.019f) {
    vec2 d=c-a;
    vec2 n=normalize(vec2(-d.y,d.x));
    quad(b,{(a+c)*.5f,-.79f},{d+normalize(d)*.008f,0},{n*2.f*r,0});
}
void arc(Batch &b,vec2 centre,float radius,float low,float high) {
    auto at=[&](float a){return centre+vec2(cos(a),sin(a))*radius;};
    for(int i=0;i<64;i++)
        tube(b,at(mix(low,high,float(i)/64)),at(mix(low,high,float(i+1)/64)));
}
Map showroom() {
    auto m=scene();
    auto &wall=material(m,{.042f,.052f,.076f},.6f);
    box(wall,{0,1.8f,-1.02f},{10,4,.22f});
    for(int i=-42;i<=42;i++)box(wall,{.08f*i,1.8f,-.87f},{.049f,4,.056f});
    auto &counter=material(m,{.035f,.025f,.028f},.33f);
    box(counter,{0,.2f,0},{8,.4f,5});
    auto &turquoise=material(m,vec3(.8f));
    turquoise.emissive={1.2f,10.8f,13.8f};
    tube(turquoise,{-.89f,1.75f},{-.66f,2.29f});
    tube(turquoise,{-.66f,2.29f},{-.43f,1.75f});
    tube(turquoise,{-.79f,1.93f},{-.53f,1.93f});
    tube(turquoise,{-.23f,1.75f},{-.23f,2.29f});
    tube(turquoise,{-.23f,2.29f},{.018f,2.29f});
    arc(turquoise,{.018f,2.15f},.14f,-1.5708f,1.5708f);
    tube(turquoise,{-.23f,2.01f},{.018f,2.01f});
    tube(turquoise,{0,2.01f},{.194f,1.75f});
    arc(turquoise,{.659f,2.02f},.27f,.75f,5.531f);
    auto &pink=material(m,vec3(.6f));
    pink.emissive={11.4f,1.3f,3.8f};
    for(float side:{-1.f,1.f})for(int i=0;i<3;i++)
        tube(pink,{side*1.14f,1.89f+.13f*i},{side*(1.72f-.15f*abs(i-1)),1.89f+.13f*i},.012f);
    auto &chrome=material(m,vec3(.7f),.185f,.91f);
    box(chrome,{0,1.141f,0},{1.4f,.147f,.426f});
    box(chrome,{0,.453f,0},{1.4f,.10f,.42f});
    box(chrome,{-.038f,1.221f,0},{.392f,.147f,.358f});
    cylinder(chrome,{.093f,.793f,.288f},.355f,.183f);
    cylinder(chrome,{.093f,.793f,.545f},.303f,.087f);
    for(float side:{-1.f,1.f}) {
        sphere(chrome,{side*1.32f,.664f,-.1f},.264f,40);
        for(int i=0;i<9;i++)box(chrome,{side*1.938f,1.04f+.118f*i,-.202f},{.274f,.026f,.293f});
    }
    auto &body=material(m,{.027f,.032f,.037f},.39f);
    box(body,{0,.787f,0},{1.413f,.577f,.448f});
    for(int j=0;j<20;j++)box(body,{-.678f+.016f*j,.785f,.239f},{.012f,.56f,.071f});
    for(int j=0;j<8;j++)box(body,{-.565f,1.206f+.012f*j,0},{.189f,.009f,.221f});
    box(body,{-.04f,1.247f,.19f},{.283f,.131f,.071f});
    cylinder(body,{.093f,.793f,.43f},.325f,.211f);
    cylinder(body,{.093f,.793f,.592f},.291f,.031f);
    for(int i=0;i<98;i++) {
        float a=i*6.2831853f/98;
        vec3 dir(cos(a),sin(a),0);
        quad(body,vec3(.093f,.793f,.454f)+dir*.331f,.013f*vec3(-dir.y,dir.x,0),{0,0,.151f});
    }
    auto &brass=material(m,{.79f,.39f,.112f},.245f,.87f);
    cylinder(brass,{.093f,.793f,.382f},.345f,.017f);
    cylinder(brass,{.093f,.793f,.609f},.252f,.011f);
    cylinder(brass,{.558f,1.146f,.211f},.048f,.025f);
    for(int j=0;j<16;j++)box(brass,{-.213f+j*.042f,.421f,.218f},{.019f,.009f,.015f});
    auto &glass=material(m,{.009f,.054f,.063f},.142f,.62f);
    cylinder(glass,{.093f,.793f,.619f},.241f,.012f);
    sphere(glass,{.093f,.793f,.584f},.183f,52);
    auto &lamp=material(m,vec3(.94f));
    lamp.emissive={15,7.23f,2.81f};
    for(float side:{-1.f,1.f})
        box(lamp,{side*1.938f,1.509f,-.212f},{.201f,1.04f,.213f});
#ifndef GAZE_BASELINE
    m.lighting.ambient=.1f;m.lighting.sun=0;m.lighting.atmosphere=false;m.lighting.emissiveProxies=false;
    gaze::Light key;key.type=gaze::LightType::Rectangle;key.position={-.7f,1.4f,3.8f};
    key.direction=normalize(vec3(.7f,-.5f,-3.6f));key.size={2.25f,1.16f};key.intensity=8.f;
    m.lighting.lights.push_back(key);
    for(float side:{-1.f,1.f}) {
        gaze::Light l;
        l.color={1,.433f,.216f};l.radius=.16f;l.position={side*1.83f,1.47f,.055f};l.intensity=2.3f;
        m.lighting.lights.push_back(l);
        l.color={.1f,.68f,1};l.position={side*.525f,2,-.648f};l.intensity=.94f;
        m.lighting.lights.push_back(l);
        l.color=side<0?vec3(.69f,.84f,1):vec3(1,.85f,.66f);
        l.position={side*1.86f,2.72f,1.97f};l.intensity=6.9f;
        m.lighting.lights.push_back(l);
    }
#endif
    return m;
}
#ifndef GAZE_BASELINE
void impulses(fs::path out) {
    auto m=scene();
    auto &back=material(m,vec3(0));back.unlit=true;
    quad(back,{0,0,-1},{10,0,0},{0,10,0});
    auto &patch=material(m,vec3(1));patch.unlit=true;
    quad(patch,{0,0,0},{.078125f,0,0},{0,.078125f,0});
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,0,1},{0,0,0},90);
    auto &o=c.graphics;
    o.antialias=1;o.metering.mode=1;o.lensBloom=true;
    std::ofstream log(out/"response.csv");
    log<<"case,levels,core,near,mid,far,edge,spread_x,spread_y,energy\n";
    constexpr int w=512,h=256;
    auto shot=[&](std::string key,float v,float strength,float stretch=1.f) {
        r->sync({{0,true,mat4(1),{0,0,0,0},1},{1,true,mat4(1),{v,v,v,0},2}});
        c.grade.bloom=strength;o.bloomStretch=stretch;
        auto stats=r->draw(c,w,h,0);
        std::vector<uint8_t> rgb(w*h*4);
        glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(rgb.size()),rgb.data());
        auto val=[&](int x,int y){return rgb[4*((y+h/2)*w+x+w/2)];};
        double energy=0,xx=0,yy=0;
        for(int j=-h/2;j<h/2;j++)for(int i=-w/2;i<w/2;i++) {
            double q=val(i,j)/255.;
            double linear=q<.04045?q/12.92:std::pow((q+.055)/1.055,2.4);
            double light=.82*linear/std::max(.00001,1.-linear);
            energy+=light;
            if(std::abs(i+.5)>5 || std::abs(j+.5)>5) {
                xx+=light*(i+.5)*(i+.5);yy+=light*(j+.5)*(j+.5);
            }
        }
        log<<key<<','<<stats.bloomLevels<<','<<+val(0,0)<<','<<+val(6,0)<<','<<+val(14,0)<<','<<+val(30,0)
           <<','<<+val(175,0)<<','<<sqrt(xx/energy)<<','<<sqrt(yy/energy)<<','<<energy<<std::endl;
        r->save(out/(key+".png"));
        require(glGetError()==GL_NO_ERROR && stats.bloomLevels==(strength?4:0),"pyramid resource state");
        return ivec4(val(0,0),val(6,0),val(14,0),val(30,0));
    };
    auto base=shot("point",8,0);
    auto bright=shot("bright",8,1);
    auto faint=shot("faint",.25f,1);
    auto medium=shot("medium",3,1);
    shot("horizontal",8,1,2.5f);
    auto reset=shot("disabled",8,0);
    require(base==reset && !base.y && !faint.y && bright.x>=base.x-6 && bright.y>medium.y &&
            bright.y>bright.z && bright.z>bright.w && bright.w>0,"lens response");
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;display.start(w,h,true);
#ifndef GAZE_BASELINE
    if(w<1000)impulses(out);
#endif
    auto m=showroom();
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({.265f,1.52f,4.52f},{0,1.332f,0},32);
    std::ofstream log(out/"shots.csv");
    log<<"case,levels,wall_ms\n";
    auto capture=[&](std::string key) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<key<<' '<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
        log<<key<<','<<stats.bloomLevels<<','<<elapsed<<std::endl;
#endif
        r->save(out/(key+".png"));
        require(glGetError()==GL_NO_ERROR,"showroom state");
    };
#ifdef GAZE_BASELINE
    c.grade.bloom=1;capture("original");
#else
    auto &o=c.graphics;
    o.metering.mode=1;o.antialias=1;o.localShadows=true;
    capture("off");
    c.grade.bloom=1;capture("legacy");
    o.lensBloom=true;capture("on");
    o.bloomStretch=2.35f;capture("wide");
    o.bloomDebug=true;capture("isolate");
    if(w<1000) {
        o.bloomDebug=false;o.metering.mode=0;o.antialias=5;o.quality=0;capture("low");
        o.quality=2;o.metering.mode=3;capture("auto");
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

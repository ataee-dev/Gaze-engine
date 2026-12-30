#include "SceneKit.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
Map terrace() {
    auto m=scene();
#ifndef GAZE_BASELINE
    m.lighting.ambient=.15f;m.lighting.sun=12.f;m.lighting.atmosphere=false;
    m.lighting.emissiveProxies=false;
#endif
    auto &wall=material(m,{.68f,.603f,.49f},.84f);
    box(wall,{0,3.54f,3.6f},{8,.22f,7.36f});
    box(wall,{0,3.1f,0},{8,.75f,.3f});
    for(float side:{-1.f,1.f}) {
        box(wall,{side*3.86f,1.66f,3.6f},{.16f,3.52f,7.2f});
        box(wall,{side*2.52f,1.66f,0},{2.96f,3.4f,.3f});
    }
    auto &oak=material(m,{.38f,.154f,.056f},.42f);
    for(int i=-18;i<18;i++)box(oak,{.222f*i,-.063f,3.51f},{.219f,.125f,7.2f});
    for(float side:{-1.f,1.f}) {
        box(oak,{side*1.07f,1.35f,.024f},{.13f,2.77f,.33f});
        box(oak,{side*2.42f,.052f,.175f},{2.73f,.104f,.048f});
        for(int j=0;j<20;j++)box(oak,{side*(2.5f+.056f*j),1.72f,.175f},{.036f,3.42f,.071f});
    }
    box(oak,{0,2.72f,.024f},{2.27f,.114f,.33f});
    auto &brass=material(m,{.69f,.459f,.197f},.26f,.89f);
    for(float side:{-1.f,1.f}) {
        box(brass,{side*1.25f,1.76f,.19f},{.043f,.73f,.076f});
        for(int i=0;i<4;i++)box(brass,{side*(1.72f+i*.145f),.32f,.59f},{.018f,.64f,.018f});
    }
    auto &lamp=material(m,{.81f,.71f,.52f});
    lamp.emissive={3.61f,1.72f,.65f};
    for(float side:{-1.f,1.f})sphere(lamp,{side*1.25f,1.78f,.252f},.1f,22);
    auto &bench=material(m,{.026f,.066f,.068f},.69f);
    for(float side:{-1.f,1.f})box(bench,{side*1.98f,.658f,.53f},{.93f,.077f,.51f});
    for(int j=0;j<4;j++) {
        auto &book=material(m,j%2?vec3(.69f,.42f,.22f):vec3(.33f,.068f,.026f));
        box(book,{-1.97f,.721f+.058f*j,.5f},{.5f-.019f*j,.052f,.32f});
    }
    auto &ceramic=material(m,{.054f,.21f,.197f},.19f);
    sphere(ceramic,{1.9f,.912f,.53f},.239f,32);
    auto &stone=material(m,{.76f,.773f,.708f},.66f);
    for(int j=0;j<16;j++)for(int i=-9;i<=9;i++)
        box(stone,{.74f*i,-.09f,-.41f-.75f*j},{.737f,.18f,.747f});
    box(stone,{0,.386f,-8.22f},{18,.772f,.317f});
    for(int i=-3;i<=3;i++) {
        box(stone,{i*2.28f,2.13f,-6.5f},{.45f,4.35f,.49f});
        box(stone,{i*2.28f,4.25f,-6.5f},{.64f,.38f,.69f});
    }
    box(stone,{0,4.59f,-6.5f},{17,.42f,.74f});
    auto &blue=material(m,{.084f,.273f,.394f});
    blue.emissive={1.31f,4.73f,9.52f};
    quad(blue,{0,4,-15},{40,0,0},{0,16,0});
    for(int i=0;i<7;i++) {
        auto &glaze=material(m,i%2?vec3(.06f,.167f,.214f):vec3(.69f,.164f,.048f),.26f);
        sphere(glaze,{(i-3)*1.13f,.394f,-5.24f},.397f,32);
    }
    return m;
}
#ifndef GAZE_BASELINE
void calibration(fs::path out,int w,int h) {
    auto m=scene();
    auto &b=material(m,vec3(1));
    b.unlit=true;
    quad(b,{0,0,0},{18,0,0},{0,10,0});
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,0,1},{0,0,0},45);
    auto &meter=c.graphics.metering;
    meter.mode=3;
    auto illuminate=[&](float v){r->sync({{0,true,mat4(1),{v,v,v,0},1}});};
    std::ofstream log(out/"meter.csv");
    log<<"case,measured,target,mean_log,count,expected\n";
    auto sample=[&](std::string name,float time,float expected) {
        auto stats=r->draw(c,193,113,time);
        auto v=r->readExposure();
        log<<name<<','<<v.x<<','<<v.y<<','<<v.z<<','<<v.w<<','<<expected<<std::endl;
        require(stats.calibrated && v.w==193*113 && std::abs(v.x-expected)<.003f,"histogram, EV or adaptation");
        return v;
    };
    float first=std::log2(.18f)-.0625f;
    illuminate(1);sample("uniform",0,first);
    illuminate(16);
    float bright=first-4.f*(1.f-std::exp(-.1f*meter.fall));
    sample("brighter",.1f,bright);
    sample("same-time",.1f,bright);
    illuminate(1);
    sample("darker",.2f,first+(bright-first)*std::exp(-.1f*meter.rise));
    sample("rewind",0,first);
    meter.mode=2;meter.aperture=4;meter.iso=100;meter.shutter=1.f/64;
    sample("EV10",.1f,-10-std::log2(1.2f));
    meter.iso=200;sample("EV9",.2f,-9-std::log2(1.2f));
    meter.mode=1;meter.hdr=true;
    std::vector<Placement> steps;
    float values[]={0,.0001f,.001f,.002f,.01f,.03f,.06f,.12f,.18f,.25f,.5f,1,2,4,8,16};
    float span=2*std::tan(radians(c.fov*.5f))*w/h;
    for(int i=0;i<16;++i) {
        float v=values[i];
        mat4 pose=translate(mat4(1),vec3(span*((i+.5f)/16-.5f),0,0));
        steps.push_back({0,true,scale(pose,vec3(span/(16*18),1,1)),{v,v,v,0},uint64_t(i+1)});
    }
    r->sync(steps);
    r->draw(c,w,h,.3f);
    r->save(out/"steps.png");r->saveHDR(out/"steps-pq.png");
    meter.mode=0;
    require(!r->draw(c,w,h,.4f).calibrated,"disabled meter");
    bool refused=false;
    try{r->saveHDR(out/"stale.png");}catch(const std::logic_error &){refused=true;}
    require(refused && glGetError()==GL_NO_ERROR,"stale PQ output");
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
#ifndef GAZE_BASELINE
    if(w<1000)calibration(out,w,h);
#endif
    auto m=terrace();
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({.13f,1.55f,4.6f},{0,1.44f,-.7f},54);
    std::ofstream log(out/"passage.csv");
    log<<"case,seconds,gain,target,mean_log,count,wall_ms\n";
    auto capture=[&](std::string name,float seconds=0.f) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,seconds);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<" "<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
        auto v=stats.calibrated?r->readExposure():vec4(0);
        require(!stats.calibrated || v.w==w*h,"pixel count");
        log<<name<<','<<seconds<<','<<v.x<<','<<v.y<<','<<v.z<<','<<v.w<<','<<elapsed<<std::endl;
        if(stats.hdrOutput)r->saveHDR(out/(name+"-pq.png"));
#endif
        r->save(out/(name+".png"));
        require(glGetError()==GL_NO_ERROR,"exposure state");
    };
#ifdef GAZE_BASELINE
    capture("original");
#else
    auto &meter=c.graphics.metering;
    capture("off");
    meter.mode=1;capture("fixed");
    meter.mode=3;capture("auto");
    meter.local=.67f;meter.hdr=true;capture("local");
    meter.hdr=false;meter.look=1;capture("amber");
    meter.look=2;capture("cool");
    if(w==640) {
        meter.look=0;meter.local=.32f;
        fs::create_directories(out/"motion");
        for(int i=0;i<41;++i) {
            float u=smoothstep(.03f,.81f,float(i)/40.f);
            c.eye={.13f*(1-u),1.55f,4.6f-7.18f*u};
            c.target=c.eye+vec3(-.13f,-.11f,-5.3f);
            std::ostringstream frame;
            frame<<"motion/f"<<std::setfill('0')<<std::setw(3)<<i;
            capture(frame.str(),i*.075f);
        }
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

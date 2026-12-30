#include "Workshop.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;display.start(w,h,true);
    auto m=workshop();
    auto &steel=material(m,{.86f,.73f,.48f},.296f,.912f);
    sphere(steel,{.72f,.273f,1.016f},.273f,52);
    auto &ball=material(m,{.54f,.115f,.047f},.44f);
    sphere(ball,{-.673f,.189f,1.34f},.189f,40);
#ifndef GAZE_BASELINE
    m.lighting.ambient=1.95f;m.lighting.sun=.14f;m.lighting.emissiveProxies=false;
#endif
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({1.68f,1.47f,4.63f},{0,.366f,.163f},34);
    c.grade.exposure=.61f;
    std::ofstream log(out/"ao.csv");
    log<<"case,active,history,changed,brighter,mean_drop,wall_ms\n";
    std::vector<uint8_t> base;
    auto shot=[&](std::string key,float t=0.f,bool reset=false) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,t);glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<key<<' '<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
        std::vector<uint8_t> rgb(size_t(w)*h*4);
        glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(rgb.size()),rgb.data());
        if(reset || base.empty())base=rgb;
        int changed=0,brighter=0;
        double drop=0;
        for(int i=0;i<w*h;i++) {
            int diff=0;
            for(int j=0;j<3;j++)diff+=int(base[4*i+j])-rgb[4*i+j];
            changed+=diff>3;brighter+=diff<-3;drop+=diff;
        }
        log<<key<<','<<stats.horizonActive<<','<<stats.horizonHistory<<','<<changed<<','<<brighter
           <<','<<drop/(w*h*3.)<<','<<elapsed<<std::endl;
        if(key=="direct-on" || key=="disabled")require(rgb==base,"direct-light or reset isolation");
        if(key=="on")require(stats.horizonActive && changed>w*h/50 && !brighter,"contact coverage");
        if(key=="rewind")require(!stats.horizonHistory,"AO rewind");
        if(key=="low")require(!stats.horizonActive,"AO tier limit");
#endif
        r->save(out/(key+".png"));
        require(glGetError()==GL_NO_ERROR,"horizon GL state");
    };
#ifdef GAZE_BASELINE
    shot("original");
#else
    auto &g=c.graphics;
    g.antialias=1;g.radius=.72f;g.ao=0;
    shot("off");
    g.horizonAO=true;g.ao=1;
    g.aoSpecular=false;shot("diffuse");
    g.aoSpecular=true;shot("on");
    g.aoDebug=1;shot("visibility");
    g.aoDebug=2;shot("bent");
    g.aoDebug=3;shot("specular");
    g.aoDebug=4;shot("raw");
    g.aoDebug=0;g.ao=0;shot("disabled");
    if(w<1000) {
        auto rig=m.lighting;rig.sun=1;rig.ambient=0;
        r->lighting(rig);
        shot("direct-off",0,true);g.ao=1;shot("direct-on");
        r->lighting(m.lighting);
        g.ao=1;
        for(std::string name:{"raw-loop","denoised","moving"}) {
            fs::create_directories(out/name);
            g.aoDebug=name=="raw-loop"?4:name=="denoised"?1:0;
            for(int i=0;i<25;i++) {
                float phase=6.283185307f*i/24;
                float x=i!=24 && name=="moving"?.59f*std::sin(phase):0;
                float y=i!=24 && name=="moving"?.38f*(1.f-std::cos(phase)):0;
                std::vector<Placement> list;
                for(size_t j=0;j<m.batches.size();j++) {
                    auto pose=j+1==m.batches.size()?translate(mat4(1),vec3(x,y,0)):mat4(1);
                    list.push_back({m.batches[j].source,true,pose,{1,1,1,0},j+1});
                }
                r->sync(list);
                std::ostringstream key;
                key<<name<<"/f"<<std::setfill('0')<<std::setw(3)<<i;
                shot(key.str(),i/24.f);
            }
        }
        shot("rewind",0);
        g.screenReflections=true;g.antialias=4;shot("reflection",.04f);
        g.quality=0;shot("low",.08f);
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

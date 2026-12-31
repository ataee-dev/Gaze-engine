#include "Office.hpp"
#include <fstream>
using namespace lab;
int main(int argc,char **argv)try {
    if(argc<4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    Office office;
    office.move(1,0);
    auto r=createOpenGL(office.map,{false,true,2});
    auto c=camera({.08f,1.52f,4.48f},{0,1.42f,0},47);
    std::ofstream log(out/"office.csv");
    log<<"case,update_ms,render_ms,floor_R,floor_G,floor_B\n";
    auto capture=[&](std::string name,float update) {
        auto start=std::chrono::steady_clock::now();
        r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<"  "<<update<<"  "<<ms<<std::endl;
        log<<name<<','<<update<<','<<ms;
#ifndef GAZE_BASELINE
        auto p=r->readRadiance(w/2,h/10);
        log<<','<<p.x<<','<<p.y<<','<<p.z;
#else
        log<<",,,";
#endif
        log<<'\n';
        r->save(out/(name+".png"));
    };
#ifdef GAZE_BASELINE
    capture("baseline",0);
#else
    auto g=Office::grid();
    auto refresh=[&](float open,float x) {
        office.move(open,x);
        r->sync(office.placements());
        auto start=std::chrono::steady_clock::now();
        g.update(office.map);
        r->probes(g);
        return float(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
    };
    if(argc==5) {
        int count=std::stoi(argv[4]);
        for(int i=0;i<count;++i) {
            float t=6.2831853f*i/(count-1);
            capture("f"+std::to_string(100+i),refresh(.5f-.5f*cos(t),1.1f*sin(t)));
        }
        return 0;
    }
    float ms=refresh(1,0);
    c.graphics.probeGI=false;
    capture("off",0);
    c.graphics.probeGI=true;
    capture("open",ms);
    c.graphics.screenGI=true;
    capture("screen",0);
    c.graphics.screenGI=false;
    c.graphics.probeDebug=true;
    capture("probes",0);
    c.graphics.probeDebug=false;
    capture("closed",refresh(0,0));
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

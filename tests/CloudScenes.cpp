#include "MountainBasin.hpp"
#include <iomanip>
#include <sstream>
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto m=basin();
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,3.8f,0},{.21f,4.14f,-1},60);
    auto &g=c.graphics;
    c.sky.hour=10.4f;
    c.grade.exposure=-.25f;
    std::ofstream log(out/"clouds.csv");
    log<<"case,time,wall_ms,width,history,cast,cover,density,steps\n";
    auto capture=[&](std::string mode,float t=0) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,t);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<mode<<" "<<elapsed<<" ms"<<std::endl;
        r->save(out/(mode+".png"));
#ifndef GAZE_BASELINE
        log<<mode<<','<<t<<','<<elapsed<<','<<stats.cloudWidth<<','<<stats.cloudTemporal<<','
           <<g.cloudShadows<<','<<g.cloudCover<<','<<g.clouds<<','<<(stats.cloudWidth?32:0)<<std::endl;
        if(w<1000 && stats.cloudWidth && (!mode.starts_with("motion/") || mode=="motion/f000" || mode=="motion/f024"))
            r->saveClouds(out/("maps-"+mode.substr(mode.find_last_of('/')+1)));
        if((mode=="patchy" && stats.cloudWidth!=768) || (mode=="low" && stats.cloudWidth) ||
           (mode=="motion/f024" && !stats.cloudTemporal) || (mode=="reset" && stats.cloudTemporal))
            throw std::runtime_error("Cloud permutation or history state");
#endif
    };
#ifdef GAZE_BASELINE
    capture("day");
    c.sky.hour=17.42f;c.target={-.21f,4.14f,1};capture("sunset");
#else
    g.physicalSky=true;
    capture("off");
    g.volumetricClouds=true;g.cloudHistory=false;
    g.cloudCover=0;capture("clear");
    g.cloudCover=.36f;g.clouds=.43f;capture("thin");
    g.cloudCover=.57f;g.clouds=1;
    g.cloudShadows=false;capture("uncast");
    g.cloudShadows=true;capture("patchy");
    g.cloudCover=.96f;g.clouds=1.45f;capture("overcast");
    c.sky.hour=17.42f;c.target={-.21f,4.14f,1};
    g.cloudCover=.57f;g.clouds=1;
    g.volumetricClouds=false;capture("sunset-off");
    g.volumetricClouds=true;capture("sunset");
    if(w<1000) {
        c.sky.hour=10.4f;c.target={.21f,4.14f,-1};
        g.wind=0;capture("still",0);capture("still-later",12.f);
        g.wind=1.65f;g.cloudHistory=true;
        fs::create_directories(out/"motion");
        for(int i=0;i<25;i++) {
            std::ostringstream name;
            name<<"motion/f"<<std::setw(3)<<std::setfill('0')<<i;
            capture(name.str(),i*.45f);
        }
        capture("reset",0);
        g.quality=0;capture("low",0);
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

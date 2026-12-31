#include "MountainBasin.hpp"
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto m=basin();
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"sky.csv");
    log<<"case,wall_ms,enabled,rebuilt,red,green,blue,lake_R,lake_G,lake_B,ev\n";
    for(auto [label,hour]:{std::pair{"dawn",6.42f},std::pair{"noon",12.f},
                           std::pair{"dusk",17.76f},std::pair{"night",22.f}}) {
        float z=hour>14?1.f:-1.f;
        auto c=camera({0,3.8,0},{-z*.21f,3.915f,z},53);
        c.sky.hour=hour;
        c.graphics.clouds=0;
        c.grade.exposure=-.25f;
        auto capture=[&](std::string mode) {
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,0);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::string name=std::string(label)+"-"+mode;
            r->save(out/(name+".png"));
            std::cout<<name<<" "<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
            auto sky=r->readRadiance(w/2,h*4/5),lake=r->readRadiance(w/2,h/6);
            log<<name<<','<<elapsed<<','<<stats.physicalSky<<','<<stats.skyUpdated<<','
               <<sky.r<<','<<sky.g<<','<<sky.b<<','<<lake.r<<','<<lake.g<<','<<lake.b<<','<<c.grade.exposure<<std::endl;
            if((mode=="on" && !stats.skyUpdated) || (mode!="on" && stats.skyUpdated) ||
               (mode=="low" && stats.physicalSky) || !std::isfinite(length(sky)+length(lake)))
                throw std::runtime_error("Atmospheric LUT state or radiance");
            if(hour==22 && mode=="on" && lake.b>sky.b*4)
                throw std::runtime_error("Unlit lake emits light at night");
            if(hour==12 && mode=="on" && (sky.b<sky.r*1.35 || sky.b<.02))
                throw std::runtime_error("Expected daytime Rayleigh sky");
#endif
        };
#ifdef GAZE_BASELINE
        capture("original");
#else
        capture("off");
        c.graphics.physicalSky=true;
        capture("on");
        if(w<1000) {
            capture("cached");
            if(hour==12) {
                r->saveAtmosphere(out/"lookups");
                c.graphics.quality=0;capture("low");
            }
        }
        if(hour==22) { c.grade.exposure=9;capture("exposed"); }
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

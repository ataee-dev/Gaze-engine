#include "Avenue.hpp"
#include <iomanip>
#include <sstream>
namespace {
Map street(bool winter) {
    auto m=avenue();
    auto &steel=material(m,{.061f,.081f,.094f},.33f,.47f);
    if(!winter) {
        for(float side:{-1.f,1.f}) {
            for(int i=0;i<32;++i) {
                float z=8-i*2.7f;
                box(steel,{side*5.09f,.44f,z},{.13f,.85f,.14f});
            }
            for(float y:{.48f,.63f,.78f})box(steel,{side*5.01f,y,-33},{.125f,.12f,85.f});
        }
        // Overhead toll canopy with a lane clear of the support.
        box(steel,{3.68f,3.05f,.28f},{3.1f,.2f,3.2f});
        box(steel,{4.9f,1.52f,.28f},{.16f,3.04f,.16f});
        for(float z:{-14.f,-41.f}) {
            for(float y:{5.05f,5.75f})box(steel,{0,y,z},{11,.1,.14});
            for(int i=0;i<14;i++)box(steel,{-5.16f+i*.79f,5.4f,z},{.063f,.73f,.063f});
        }
        auto &sign=material(m,{.035,.16,.14});
        for(float x:{-2.6f,2.6f})box(sign,{x,5.45f,-13.86f},{3.82f,1.37f,.1f});
        auto &ink=material(m,vec3(.72));
        for(float x:{-2.6f,2.6f}) {
            box(ink,{x,5.67f,-13.79f},{2.5f,.14f,.03f});
            for(int i=0;i<3;i++)box(ink,{x,5.35f-.11f*i,-13.79f},{.68f-.26f*i,.115f,.03f});
        }
    } else {
        for(int i=0;i<8;i++) {
            float z=.28f-7.7f*i;
            for(float side:{-1.f,1.f}) {
                box(steel,{side*4.82f,1.47f,z},{.105f,2.94f,.105f});
                box(steel,{side*4.18f,2.93f,z},{1.35f,.078f,.09f});
                box(steel,{side*3.77f,2.78f,z},{.39f,.08f,.39f});
                box(steel,{side*3.77f,2.39f,z},{.36f,.076f,.36f});
                for(float dx:{-.14f,.14f})box(steel,{side*3.77f+dx,2.62f,z+.14f},{.023f,.45f,.023f});
            }
        }
        auto &awning=material(m,{.34f,.038f,.02f});
        // Sheltered loading bay and alternating shop fronts.
        box(awning,{4.48f,3.05f,.28f},{3.25f,.2f,3.2f});
        for(float side:{-1.f,1.f})for(int i=0;i<9;i++)
            box(awning,{side*6.53f,2.87f,2.4f-i*6.48f},{2.24f,.13f,6.4f});
        auto &wood=material(m,{.16f,.072f,.03f});
        for(float side:{-1.f,1.f})for(int i=0;i<9;i++) {
            float z=2.4f-i*6.48f;
            for(int j=0;j<6;j++)box(wood,{side*6.91f,1.48f,z-2.66f+j*1.07f},{.29f,2.94f,.095f});
            box(wood,{side*6.91f,2.31f,z},{.27f,.098f,6.41f});
            for(float dy:{.41f,.84f})box(wood,{side*5.86f,dy,z},{.26f,.12f,2.7f});
        }
        auto &bulbs=material(m,vec3(.8f));
        bulbs.emissive={5.8f,2.36f,.75f};
        for(float side:{-1.f,1.f})for(int i=0;i<8;i++) {
            float z=.28f-7.7f*i;
            box(bulbs,{side*3.77f,2.59f,z},{.27f,.36f,.27f});
#ifndef GAZE_BASELINE
            auto &lamp=m.lighting.lights.at((side>0?16:0)+i);
            lamp.position={side*3.77f,2.26f,z};
            lamp.color={1.f,.4f,.12f};lamp.intensity=18.f;
#endif
        }
    }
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
    std::ofstream log(out/"precipitation.csv");
    log<<"case,seconds,wall_ms,grid,instances,liquid,solid,road_y,roof_y,roof_liquid,roof_solid,lights\n";
    for(bool winter:{false,true}) {
        auto m=street(winter);
        auto r=createOpenGL(m,{false,true,2});
        std::string type=winter?"snow":"rain";
        auto c=camera({-1.42f,winter?1.32f:.91f,5.42f},{.29f,1.21f,-2.16f},48);
        c.grade.bloom=.21f;
        auto draw=[&](std::string name,float t) {
            auto start=std::chrono::steady_clock::now();
            auto s=r->draw(c,w,h,t);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<name<<" "<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
            vec4 road{},roof{};
            auto &g=c.graphics;
            if(g.precipitation.enabled && g.quality!=0) {
                if(s.precipitationGrid!=512)throw std::runtime_error("Missing surface grid");
                road=r->readPrecipitation({-1.f,1.f});
                roof=r->readPrecipitation({3.66f,.28f});
                if(!(abs(road.z)<.002f && abs(roof.z-3.15f)<.002f))
                    throw std::runtime_error("Receiver height or shelter");
                if(name.ends_with("-on") && (road[winter?1:0]<.86f || !s.weatherInstances))
                    throw std::runtime_error("Missing deposit");
                if(name.ends_with("-dry") && length(vec2(road))>.001f)
                    throw std::runtime_error("Drying or reset");
            } else if(s.precipitationGrid || s.weatherInstances)throw std::runtime_error("Weather fallback");
            if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error in "+name);
            log<<name<<','<<t<<','<<elapsed<<','<<s.precipitationGrid<<','<<s.weatherInstances
               <<','<<road.x<<','<<road.y<<','<<road.z<<','<<roof.z<<','<<roof.x<<','<<roof.y<<','<<s.lights<<std::endl;
#endif
            r->save(out/(name+".png"));
        };
        for(bool night:{false,true}) {
            std::string prefix=type+(night?"-night-":"-day-");
            c.grade.exposure=night?.53f:-.83f;
            float t=winter?420.f:72.f;
            c.sky.hour=night?22.f:13.f;
            c.sky.rain=winter?0:1;c.sky.snow=winter?1:0;
            c.sky.wet=winter?0:1;c.sky.cover=winter?1:0;
#ifdef GAZE_BASELINE
            draw(prefix+"original",t);
#else
            auto &g=c.graphics;
            auto &p=g.precipitation;
            g.hybridRoad=true;g.localReflections=false;
            p.enabled=false;
            draw(prefix+"off",t);
            p.enabled=true;p.temperature=winter?-6.f:12.f;
            c.sky.wet=c.sky.cover=c.sky.rain=c.sky.snow=0;
            draw(prefix+"dry",0);
            c.sky.rain=winter?0:1;c.sky.snow=winter?1:0;
            if(w==640 && night) {
                for(int k=1;k<6;k++)draw(type+"-build"+std::to_string(k),t*float(k)/6.f);
            }
            draw(prefix+"on",t);
            if(!night || w!=640)continue;
            p.lighting=false;draw(prefix+"unlit",t);p.lighting=true;
            p.impacts=false;draw(prefix+"no-impact",t);p.impacts=true;
            p.particles=false;draw(prefix+"ground",t);p.particles=true;
            fs::create_directories(out/type);
            for(int i=0;i<24;i++) {
                std::ostringstream name;
                name<<type<<"/f"<<std::setw(3)<<std::setfill('0')<<i;
                draw(name.str(),t+i/30.f);
            }
            c.eye.x+=.75f;c.target.x+=.75f;
            draw(prefix+"move",t+1);
            c.eye.x-=.75f;c.target.x-=.75f;
            c.sky.rain=c.sky.snow=0;
            p.temperature=24.f;
            draw(prefix+"thaw",t+240);
            draw(prefix+"melted",t+480);
            draw(prefix+"evaporating",t+3400);
            draw(prefix+"finish-dry",t+8000);
            draw(prefix+"rewind",0);
            g.quality=0;draw(prefix+"low",0);
#endif
        }
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

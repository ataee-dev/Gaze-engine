#include "Badlands.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
Camera fly(float t) {
    float z=8.f-47.f*t;
    float x=wash::axis(z);
    vec3 eye(x+.28f, wash::ground(x,z)+1.62f+5.73f*t*t,z);
    float to=z-8.f;
    float look=wash::axis(to);
    return camera(eye,{look+.97f,wash::ground(look,to)+1.32f,to},56);
}
std::string frame(int i) {
    std::ostringstream s;s<<'f'<<std::setfill('0')<<std::setw(3)<<i;return s.str();
}
}
int main(int argc,char **argv)try {
    if(argc<5 || argc>7)return 2;
    fs::path out(argv[1]);fs::create_directories(out);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    bool basic=argc>=6 && std::string(argv[5])=="basic";
    bool motion=basic || (argc>=6 && std::string(argv[5])=="motion");
    bool preview=argc>=6 && std::string(argv[5])=="preview";
    float error=argc>=7?std::stof(argv[6]):std::min(8.f,3.8f*h/1080.f);
    Display display;display.start(w,h,true);
    auto map=wash::scene(argv[4]);
    auto near=fly(0),far=fly(1);
    Settings settings{false,true,2};
    std::ofstream log(out/"stream.csv");
    log<<"case,triangles,draws,groups,visible,fine,missing,slots,resident,reads,evictions,upload,pool,base,control,wall_ms\n";
#ifndef GAZE_BASELINE
    settings.geometryPrefetch=!basic;
    settings.exactGeometryStats=true;
    auto file=out/"rock.gzc";
    gaze::writeClusters(file,wash::generate());
    map.batches.push_back(gaze::openClusters(file,24*1024*1024,512));
    wash::finish(map.batches.back());
    std::cout<<"Archive "<<fs::file_size(file)<<" bytes\n";
#else
    wash::dense(map,wash::generate());
#endif
    auto r=createOpenGL(map,settings);
    auto shot=[&](Camera c,std::string key,bool enabled,int mode=0,bool save=true) {
        c.sky.hour=15.1f;c.grade.exposure=-.73f;
        Atmosphere weather;weather.sun=sunAt(c.sky.hour);weather.car=c.eye;
        weather.heading=normalize(c.target-c.eye);
        r->atmosphere(weather);
#ifndef GAZE_BASELINE
        c.graphics.meshError=error;c.graphics.streamGeometry=enabled;
        c.graphics.antialias=1;c.graphics.geometryDebug=mode;
#endif
        auto start=std::chrono::steady_clock::now();
        auto s=r->draw(c,w,h,.7f);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        require(glGetError()==GL_NO_ERROR,"Badlands GL error");
        log<<key<<','<<s.triangles<<','<<s.draws;
#ifndef GAZE_BASELINE
        log<<','<<s.geometryClusters<<','<<s.geometryVisible<<','<<s.geometryFine
           <<','<<s.geometryMissing<<','<<s.geometrySlots<<','<<s.geometryResident<<','
           <<s.geometryReads<<','<<s.geometryEvictions<<','<<s.geometryUpload<<','
           <<s.geometryPoolBytes<<','<<s.geometryBaseBytes<<','<<s.geometryControlBytes;
        require(!s.geometryFaults && !s.geometryDelayed && s.geometryResident<=s.geometrySlots &&
                s.geometryReads<=512 && s.geometryPoolBytes<=24*1024*1024,"stream budget");
        if(enabled)require(s.geometryVisible && s.geometryVisible<s.geometryClusters &&
            s.triangles==107520+48*s.geometryVisible+176*s.geometryFine,"indirect counts");
#else
        log<<",0,0,0,0,0,0,0,0,0,0,0,0";
#endif
        log<<','<<ms<<std::endl;
        if(save) {
            fs::create_directories((out/key).parent_path());
            r->save(out/(key+".png"));
        }
        return s;
    };
#ifdef GAZE_BASELINE
    shot(near,"near-original",false);
    shot(far,"far-original",false);
#else
    auto settle=[&](Camera c,std::string label) {
        for(int i=0;i<7;++i) {
            auto s=shot(c,label+"-fill-"+std::to_string(i),true,0,false);
            if(!s.geometryMissing || (!s.geometryReads && i>0))return;
        }
    };
    if(motion) {
        settle(near,"warm");
        for(int i=0;i<25;i++)shot(fly(i/24.f),"walk/"+frame(i),true);
        if(!basic) {
            r.reset();
            r=createOpenGL(map,settings);
            settle(near,"debug-warm");
            for(int i=0;i<25;i++)shot(fly(i/24.f),"cache/"+frame(i),true,4);
        }
    } else {
        for(int j:{0,1}) {
            auto c=j?far:near;
            std::string key=j?"far":"near";
            shot(c,key+"-off",false);
            shot(c,key+"-requests",true,4);
            settle(c,key);
            auto first=shot(c,key+"-on",true);
            auto again=shot(c,key+"-repeat",true,0,false);
            require(first.geometryFine>0 && again.geometryReads==0 &&
                    first.triangles==again.triangles,"static thrash");
            if(!j) {
                shot(c,"clusters",true,1);shot(c,"triangles",true,2);
            }
            shot(c,key+"-lod",true,3);
            shot(c,key+"-resident",true,4);
            if(preview)break;
        }
    }
    r.reset();map.batches.pop_back();
    fs::remove(file);
    wash::dense(map,wash::generate());
    r=createOpenGL(map,settings);
    if(motion)for(int i=0;i<25;i++)shot(fly(i/24.f),"full/"+frame(i),false);
    else {
        shot(near,"near-full",false);
        if(!preview)shot(far,"far-full",false);
    }
#endif
    return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

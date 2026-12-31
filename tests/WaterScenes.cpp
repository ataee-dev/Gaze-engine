#include "WaterGeometry.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <iomanip>
#include <sstream>
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
#ifndef GAZE_BASELINE
void analytic(fs::path out) {
    auto m=scene();
    auto &surface=material(m,vec3(1));
    surface.response=Response::Water;
    quad(surface,{0,0,0},{80,0,0},{0,0,-80});
    auto &floor=material(m,vec3(1));
    floor.unlit=true;
    quad(floor,{0,-3,0},{80,0,0},{0,0,-80});
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,1,0},{0,0,-1},36);
    auto &water=c.graphics.interfaceWater;
    water.enabled=true;water.waves=0;water.foam=false;water.debug=1;
    water.scattering={0,0,0};
    std::ofstream log(out/"interface.csv");
    log<<"case,angle_degrees,eta,analytic,measured,error,height\n";
    for(float height:{1.f,-1.f,.0084375f,-.0084375f})for(float angle:{.5f,30.f,45.f,48.f,49.f,52.f,65.f,80.f}) {
        bool below=height<0;
        c.eye={0,height,0};
        c.target=c.eye+vec3(0,(below?1.f:-1.f)*cos(radians(angle)),-sin(radians(angle)));
        r->draw(c,193,113,0);
        auto rgb=r->readRadiance(96,56);
        double eta=below?water.ior:1./water.ior;
        double mu=std::cos(double(radians(angle))),ct2=1-eta*eta*(1-mu*mu),expected=1;
        if(ct2>0) {
            double ct=std::sqrt(ct2);
            expected=.5*(std::pow((eta*mu-ct)/(eta*mu+ct),2)+std::pow((mu-eta*ct)/(mu+eta*ct),2));
        }
        log<<(abs(height)<.09f?"near-":"")<<(below?"under":"above")<<angle<<','<<angle<<','<<eta<<','
           <<expected<<','<<rgb.r<<','<<abs(expected-rgb.r)<<','<<height<<std::endl;
        require(std::abs(expected-rgb.r)<.002,"water Fresnel value");
    }
    water.debug=0;
    c.target={0,-3,-.001f};
    std::ofstream depth(out/"depth.csv");
    depth<<"case,metres,red,green,blue,error\n";
    for(float path:{.5f,1.f,2.f,2.9f}) {
        c.eye={0,path-3,0};
        auto s=r->draw(c,193,113,0);
        vec3 rgb=r->readRadiance(96,56);
        float err=length(rgb-glm::exp(-path*glm::make_vec3(water.extinction.data())));
        depth<<"path"<<path<<','<<path<<','<<rgb.r<<','<<rgb.g<<','<<rgb.b<<','<<err<<std::endl;
        require(s.submerged && err<.002,"submerged extinction");
    }
    c.graphics.quality=0;
    require(!r->draw(c,193,113,0).waterSteps,"water fallback");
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
    if(w<1000)analytic(out);
#endif
    auto m=pool();
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"pool.csv");
    log<<"case,seconds,eye_height,wall_ms,steps,submerged\n";
    auto capture=[&](Camera &c,std::string name,float time=0) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,time);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<" "<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
        log<<name<<','<<time<<','<<c.eye.y<<','<<elapsed<<','<<stats.waterSteps<<','<<stats.submerged<<std::endl;
        auto &o=c.graphics.interfaceWater;
        require(stats.waterSteps==(o.enabled?5:0),"water quality");
        require(stats.submerged==(o.enabled && c.eye.y<0 && !o.debug),"incorrect medium");
        require(glGetError()==GL_NO_ERROR,"water GL state");
#endif
        r->save(out/(name+".png"));
    };
    auto above=camera({-.93f,2.61f,4.52f},{.24f,-.24f,-.18f},53);
    auto under=camera({-1.11f,-.93f,2.39f},{-.42f,.11f,-.21f},74);
    for(bool submerged:{false,true}) {
        auto c=submerged?under:above;
        c.sky.hour=14.75f;c.grade.exposure=-.86f;
        std::string prefix=submerged?"below-":"above-";
#ifdef GAZE_BASELINE
        capture(c,prefix+"original");
#else
        auto &o=c.graphics.interfaceWater;
        capture(c,prefix+"off");
        o.enabled=true;
        capture(c,prefix+"on");
        o.debug=1;capture(c,prefix+"reflectance");
        if(!submerged) {
            o.debug=2;capture(c,prefix+"length");
            o.debug=3;capture(c,prefix+"foam");
            o.debug=0;o.foam=false;capture(c,prefix+"bare");
        }
#endif
    }
#ifndef GAZE_BASELINE
    if(w==640) {
        fs::create_directories(out/"motion");
        std::vector<Placement> placements;
        for(auto &b:m.batches)placements.push_back({b.source,false,mat4(1),{1,1,1,0}});
        for(int i=0;i<=32;i++) {
            float t=float(i)/32;
            float y=1.07f-2.03f*t;
            auto c=camera({-1.11f,y,2.39f},{-.42f,.11f,-.21f},64);
            c.sky.hour=14.75f;c.grade.exposure=-.86f;
            c.graphics.interfaceWater.enabled=true;
            placements.back().world=translate(mat4(1),vec3(0,.68f*cos(t*3.14159265f),0));
            r->sync(placements);
            std::ostringstream name;
            name<<"motion/f"<<std::setw(3)<<std::setfill('0')<<i;
            capture(c,name.str(),t*1.6f);
        }
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

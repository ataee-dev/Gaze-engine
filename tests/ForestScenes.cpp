#include "Understory.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
#ifndef GAZE_BASELINE
#include "Planting.hpp"
#include "Canopy.hpp"
#endif
using namespace lab;
namespace {
float hill(float x,float z) {
    return .094f*x-.065f*z+.48f*sin(.48f*x)*sin(.34f*z)+1.4f*sin(.14f*x)*sin(.24f*z);
}
#ifndef GAZE_BASELINE
void survey(const fs::path &layout) {
    std::ofstream out(layout);
    out<<std::setprecision(9);
    for(int layer=0;layer<=1;layer++) {
        auto habitat=[&](vec2 p) {
            float x=p.x,z=p.y,d=abs(x-1.6f*sin(.17f*z));
            bool open=(d<(layer?.93f:2.6f) || length(p)<(layer?1.3f:4.9f));
            float density=open?0.f:layer?.58f:.91f;
            return gaze::Habitat{hill(x,z),1,density};
        };
        gaze::PlantingRule rule=layer?gaze::PlantingRule{6992,1.14f,.7f,.44f,1.37f}:
                                        gaze::PlantingRule{501,1.68f,.7f,6.1f,14.6f};
        auto plants=gaze::plantTile(layer?vec2(-16,-23):vec2(-39,-56),
                                   layer?vec2(16,12):vec2(39,26),rule,habitat);
        gaze::visitPlants(plants,[&](auto &p) {
            out<<(layer?3:p.id%3)<<' '<<p.foot.x<<' '<<p.foot.z<<' '<<p.yaw<<' '<<p.scale<<'\n';
        });
    }
}
#endif
Map woodland(const fs::path &asset,const fs::path &layout) {
    Map m(asset);
    std::erase_if(m.batches,[](const Batch &b){return b.source<7 || b.source>13;});
    if(m.batches.size()!=7)throw std::runtime_error("Vesper revision");
    for(auto &b:m.batches)b.transforms.clear();
#ifdef GAZE_BASELINE
    for(int i=0;i<3;i++)grove::crown(m.batches[i]);
#else
    gaze::prepareConifers(m);
    m.outdoor=true;
#endif
    std::mt19937 rng(319);
    auto random=[&](){return float(rng()%65536)/65536.f;};
    for(int i=4;i<7;i++) {
        auto &b=m.batches[i];
        vec3 lo(1.e20f),hi(-1.e20f);
        for(auto &v:b.vertices){lo=min(v.p,lo);hi=max(v.p,hi);}
        float width=std::max(hi.x-lo.x,hi.z-lo.z);
        vec3 anchor{(lo.x+hi.x)*.5f,lo.y+.41f*(hi.y-lo.y),(lo.z+hi.z)*.5f};
        for(int j=0;j<90;j++) {
            float x=-18+36*random(),z=-26+42*random();
            float size=(.09f+pow(random(),3.f)*1.6f)/width;
            if(abs(x)<1.9f && z>-.5f)continue;
            auto p=rotate(translate(mat4(1),vec3(x,hill(x,z),z)),random()*6.28f,vec3(0,1,0));
            b.transforms.push_back(scale(p,vec3(size))*translate(mat4(1),-anchor));
        }
    }
    grove::bush(m);
    auto place=[&](int i,float x,float z,float angle,float size) {
        auto pose=rotate(translate(mat4(1),vec3(x,hill(x,z),z)),angle,vec3(0,1,0));
        auto model=scale(pose,vec3(size));
        m.batches[i==3?7:i].transforms.push_back(model);
        m.batches[i==3?8:3].transforms.push_back(model);
    };
    float x,z,angle,size;
    int i;
    std::ifstream in(layout);
    while(in>>i>>x>>z>>angle>>size)place(i,x,z,angle,size);
    if(m.batches[3].transforms.size()<500 || m.batches[8].transforms.size()<120)
        throw std::runtime_error("Missing forest survey");
    place(3,0,0,.24f,1.23f);
    place(3,-.88f,.1f,1.7f,.78f);
    grove::tuft(m);
    for(int j=0;j<3900;j++) {
        float x=-11+22*random(),z=-11+23*random();
        float margin=abs(x-1.6f*sin(.17f*z))+.33f*sin(3*x+z);
        float patch=.5f+.31f*cos(1.7f*x)*sin(2.6f*z)+.27f*sin(.83f*x-1.8f*z);
        if(margin<.48f+patch*.85f || (patch<.34f && random()>.24f))continue;
        float size=.36f+1.23f*random();
        auto p=rotate(translate(mat4(1),vec3(x,hill(x,z),z)),random()*6.28f,vec3(0,1,0));
        m.batches.back().transforms.push_back(scale(p,vec3(size)));
    }
    auto &soil=material(m,{.62f,.55f,.39f},.84f);
    soil.color=4;soil.normal=5;
    for(int j=0;j<=224;j++)for(int i=0;i<=224;i++) {
        float x=.5f*i-56,z=.5f*j-64;
        vec3 n=normalize(vec3(hill(x-.2f,z)-hill(x+.2f,z),.4f,hill(x,z-.2f)-hill(x,z+.2f)));
        Vertex vertex{{x,hill(x,z),z},n,{x*.39f,-z*.39f}};
        float moss=smoothstep(.86f,4.7f,abs(x-1.6f*sin(.17f*z))+.74f*sin(1.38f*z));
        vertex.color={mix(vec3(1,.93f,.83f),vec3(.39f,.66f,.32f),moss),1};
        soil.vertices.push_back(vertex);
        auto k=uint32_t(soil.vertices.size())-1u;
        if(i && j)soil.indices.insert(soil.indices.end(),{k-226,k-1,k,k-226,k,k-225});
    }
    // A mountain road follows the western border. In a068f23 the presence
    // of this material selects the driving shaders.
    auto &road=material(m,vec3(.65f),.88f);
    road.color=0;road.normal=1;
#ifdef GAZE_BASELINE
    road.name="Asphalt";
#else
    road.response=Response::Road;
#endif
    quad(road,{-44,.3f,0},{6,0,0},{0,0,-94});
    for(size_t j=7;j<m.batches.size();j++)m.batches[j].source=int(j)+7;
    return m;
}
}
int main(int argc,char **argv)try {
    if(argc!=5 && argc!=6)return 2;
    float budget=argc==6?std::stof(argv[5]):.55f;
    if(!(budget>0 && budget<=8))throw std::runtime_error("Expected pixel budget above 0 and at most 8");
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    auto layout=out/"layout.txt";
#ifndef GAZE_BASELINE
    survey(layout);
#else
    out/="old";
    fs::create_directories(out);
#endif
    auto m=woodland(argv[4],layout);
    Display display;display.start(w,h,true);
    auto r=createOpenGL(m,{false,true,2});
    const auto nearCam=camera({.11f,1.29f,.74f},{-.025f,1.025f,.24f},39);
    const auto farCam=camera({1.66f,1.48f,9.71f},{-.08f,2.24f,-.5f},55);
    std::ofstream log(out/"canopy.csv");
    log<<"case,submitted,visible,draws,triangles,reduced,saved,wall_ms\n";
    auto capture=[&](Camera c,std::string key,float t,bool enabled,bool lod) {
        c.sky.hour=8.83f;
        c.grade.exposure=-.68f;
        c.graphics.wind=1.4f;
#ifndef GAZE_BASELINE
        c.graphics.antialias=1;
        if(key=="focus") {
            c.graphics.depthOfField=true;
            c.graphics.metering.aperture=2.8f;
            c.grade.focus=.58f;
        }
        c.graphics.sunFilter=2;
        c.graphics.sunNormalBias=.52f;
        c.graphics.vegetation=enabled;
        c.graphics.meshError=lod?budget:0;
#endif
        Atmosphere weather;weather.car=c.eye;weather.sun=sunAt(c.sky.hour);
        r->atmosphere(weather);
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,t);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(glGetError()!=GL_NO_ERROR || stats.instances<100 || stats.instances>=stats.submitted)
            throw std::runtime_error("Invalid forest draw");
        size_t reduced=0,saved=0;
#ifndef GAZE_BASELINE
        reduced=stats.reducedInstances;saved=stats.trianglesSaved;
        if(!stats.fabric || (key=="grove-on" && !saved) || (!lod && saved))throw std::runtime_error("Vegetation path");
#endif
        log<<key<<','<<stats.submitted<<','<<stats.instances<<','<<stats.draws<<','<<stats.triangles<<','
           <<reduced<<','<<saved<<','<<elapsed<<std::endl;
        fs::create_directories((out/key).parent_path());
        r->save(out/(key+".png"));
    };
    for(int i=0;i<2;i++) {
        auto c=i?farCam:nearCam;
        std::string label=i?"grove":"blade";
#ifdef GAZE_BASELINE
        capture(c,label+"-original",1.3f,false,false);
#else
        capture(c,label+"-off",1.3f,false,false);
        capture(c,label+"-on",1.3f,true,true);
        capture(c,label+"-full",1.3f,true,false);
#endif
    }
#ifndef GAZE_BASELINE
    capture(nearCam,"focus",1.3f,true,true);
    if(w==640 && h==360)for(int j=0;j<=24;j++) {
        float u=smoothstep(0.f,1.f,j/24.f);
        auto c=camera(mix(nearCam.eye,farCam.eye,u),mix(nearCam.target,farCam.target,u),mix(nearCam.fov,farCam.fov,u));
        std::ostringstream name;
        name<<"/f"<<std::setfill('0')<<std::setw(3)<<j;
        capture(c,"walk"+name.str(),j/12.f,true,true);
        capture(c,"full"+name.str(),j/12.f,true,false);
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

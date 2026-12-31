#include "SceneKit.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
#ifndef GAZE_BASELINE
#include "Animation.hpp"
#include <nlohmann/json.hpp>
#endif
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
#ifndef GAZE_BASELINE
void verify(const Map &m,const fs::path &asset,const fs::path &out) {
    auto &rig=*m.animation;
    require(rig.list().size()==1 && rig.list()[0].duration==2 && rig.list()[0].name=="Flex","clip metadata");
    require(m.batches.size()==2 && m.batches[0].levels.empty(),"deforming instances");
    float peak=0;
    for(float t:{-1.f,0.f,.5f,1.f,1.5f,1.999f,2.f,3.f}) {
        auto pose=rig.sample(0,t);
        auto u=std::clamp(t*.5f,0.f,1.f);
        float weight=u*u*(3-2*u)+u*(1-u)*(1-u);
        float angle=radians(50.f)*u;
        for(size_t i=0;i<pose[0].vertices.size();i++) {
            auto p=m.batches[0].vertices[i].p;
            auto &v=pose[0].vertices[i];
            p.y-=.26f*weight*p.x*p.x;
            vec3 q=p-vec3(.3f,0,0);
            vec3 rotated{q.x*std::cos(angle)-q.y*std::sin(angle)+.3f,
                         q.x*std::sin(angle)+q.y*std::cos(angle),q.z};
            auto expected=mix(p,rotated,std::clamp(p.x+.5f,0.f,1.f))+vec3(0,.38f*u,0);
            peak=std::max(peak,distance(expected,v.p));
            require(std::abs(length(v.n)-1)<1.e-5f && std::abs(dot(v.n,vec3(v.tangent)))<1.e-5f,"tangent basis");
            require(distance(pose[0].center,v.p)<=pose[0].radius+1.e-5f,"stale bounds");
            auto point=m.batches[1].vertices[i].p;
            point.y-=.26f*.16f*point.x*point.x;
            require(distance(pose[1].vertices[i].p,point)<1.e-5f,"per-node morph defaults");
        }
        require(pose[1].world[0].x==(t>=2?.85f:1.f) && pose[1].world[3].y==-.66f,"STEP at final key");
    }
    require(peak<1.e-5f,"joint, morph or inverse bind mismatch");
    std::cout<<"largest vertex error "<<peak<<std::endl;
    bool rejected=false;
    try{rig.sample(0,NAN);}catch(const std::runtime_error &){rejected=true;}
    require(rejected,"NaN clip time");
    auto malformed=out/"invalid";
    fs::create_directories(malformed);
    for(auto file:{"wing.gltf","wing.gltf.render.json","wing.bin"})
        fs::copy_file(asset.parent_path()/file,malformed/file,fs::copy_options::overwrite_existing);
    auto doc=nlohmann::json::parse(std::ifstream(asset));
    auto modify=[&](size_t accessor,size_t offset,const void *p,size_t bytes) {
        size_t view=doc.at("accessors").at(accessor).at("bufferView");
        size_t start=doc.at("bufferViews").at(view).at("byteOffset");
        std::fstream f(malformed/"wing.bin",std::ios::in|std::ios::out|std::ios::binary);
        f.seekp(start+offset);
        f.write(static_cast<const char*>(p),bytes);
    };
    auto invalid=[&]() {
        try{Map bad(malformed/"wing.gltf");}catch(const std::runtime_error &){return true;}
        return false;
    };
    uint8_t id=9;
    size_t joints=doc["meshes"][0]["primitives"][0]["attributes"]["JOINTS_0"];
    modify(joints,0,&id,1);
    require(invalid(),"bad joint accepted");
    id=0;modify(joints,0,&id,1);
    float zero=0;
    modify(doc["animations"][0]["samplers"][0]["input"],4,&zero,4);
    require(invalid(),"duplicate key accepted");
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=5)return 2;
    fs::path out(argv[1]),asset(argv[4]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Map m(asset);
#ifndef GAZE_BASELINE
    if(w<640)verify(m,asset,out);
#endif
    auto &floor=material(m,{.18f,.19f,.22f},.47f);
    quad(floor,{0,-1.03f,0},{16,0,0},{0,0,-16});
    auto &back=material(m,{.13f,.154f,.17f},.69f);
    quad(back,{0,1,-1.65f},{16,0,0},{0,7,0});
    Display d;d.start(w,h,true);
    auto renderer=createOpenGL(m,{false,true,2});
    Camera c=camera({1.34f,.78f,4.92f},{0,-.018f,0},28);
    c.grade.exposure=-.47f;
    std::ofstream log(out/"timing.csv");
    log<<"case,seconds,pose_ms,draw_ms,triangles\n";
    auto capture=[&](std::string key,float t) {
        using Clock=std::chrono::steady_clock;
        auto start=Clock::now();
#ifndef GAZE_BASELINE
        if(t>=0)renderer->animate(0,t);
#endif
        auto sampled=Clock::now();
        auto stats=renderer->draw(c,w,h,0);
        glFinish();
        auto elapsed=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
        log<<key<<','<<t<<','<<elapsed(start,sampled)<<','<<elapsed(sampled,Clock::now())<<','<<stats.triangles<<'\n';
        require(glGetError()==GL_NO_ERROR,"animated GL state");
        renderer->save(out/(key+".png"));
    };
#ifdef GAZE_BASELINE
    capture("wing-original",-1);
#else
    capture("wing-off",-1);
    capture("wing-on",2);
    capture("wing-half",1);
    capture("wing-repeat",2);
    if(w==640) {
        fs::create_directories(out/"flex");
        for(int i=0;i<=24;i++) {
            std::ostringstream key;
            key<<"flex/f"<<std::setw(3)<<std::setfill('0')<<i;
            capture(key.str(),(12-std::abs(i-12))/6.f);
        }
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

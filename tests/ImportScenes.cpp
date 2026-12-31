#include "SceneKit.hpp"
#include <fstream>
using namespace lab;
int main(int argc,char **argv)try {
    if(argc!=5)return 2;
    fs::path out(argv[1]),assets(argv[4]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    std::ofstream log(out/"imports.csv");
    log<<"case,triangles,wall_ms\n";
    for(auto name:{"TextureCoordinateTest","TextureSettingsTest","AlphaBlendModeTest","TextureTransformTest"}) {
        const std::string id=name;
        const auto src=assets/(id=="TextureTransformTest"?id+"/"+id+".gltf":id+".glb");
        std::unique_ptr<Map> data;
        try {data=std::make_unique<Map>(src);}
        catch(const std::exception &e) {
#ifdef GAZE_BASELINE
            if(id=="TextureTransformTest") {
                log<<id<<" rejected by original renderer ("<<e.what()<<"),0,0\n";
                continue;
            }
#endif
            throw;
        }
        auto &m=*data;
        vec3 lo(1.e20f),hi(-1.e20f);
        for(auto &b:m.batches)for(auto &world:b.transforms)for(auto &vertex:b.vertices) {
            vec3 p=vec3(world*vec4(vertex.p,1));
            lo=glm::min(lo,p);hi=glm::max(hi,p);
        }
        vec3 mid=.5f*(lo+hi),extent=hi-lo;
        float z=std::max(extent.x*float(h)/w,extent.y)*2.12f+.5f*extent.z;
        auto c=camera(mid+vec3(0,0,z),mid,30);
        auto capture=[&](std::string stem) {
            auto r=createOpenGL(m,{false,true,2});
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,0);
            glFinish();
            double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error in "+stem);
            std::cout<<stem<<" "<<ms<<std::endl;
            log<<stem<<','<<stats.triangles<<','<<ms<<std::endl;
            r->save(out/(stem+".png"));
        };
#ifdef GAZE_BASELINE
        capture(id);
#else
        m.lighting.sun=0;m.lighting.ambient=.15f;m.lighting.atmosphere=false;
        auto &light=m.lighting.lights.emplace_back();
        light.type=gaze::LightType::Directional;
        light.direction={.36f,-.41f,-1};light.intensity=2.6f;
        capture(id);
        if(id=="TextureCoordinateTest")continue;
        for(auto &b:m.batches) {
            b.views={};
            if(b.alphaMode==gaze::AlphaMode::Blend)b.alphaMode=gaze::AlphaMode::Opaque;
        }
        capture(id+"-off");
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

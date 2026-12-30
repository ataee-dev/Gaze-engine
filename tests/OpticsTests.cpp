#include "SceneKit.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
using namespace lab;
void check(bool valid,const char *label) {
    if(!valid)throw std::runtime_error(label);
}

int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    auto doc=nlohmann::json::parse(std::ifstream("tests/photometry/fixture.gltf"));
    doc["meshes"][0]["primitives"][0]["material"]=0;
    doc["materials"]=nlohmann::json::parse(R"([{"extensions":{
        "KHR_materials_ior":{"ior":2.0},
        "KHR_materials_sheen":{"sheenColorFactor":[1,0,0],"sheenRoughnessFactor":0.4},
        "KHR_materials_anisotropy":{"anisotropyStrength":0.8,"anisotropyRotation":0.3}
    }}])");
    std::ofstream(argv[1])<<doc;
    Map imported(argv[1]);
    const auto &a=imported.batches.at(0);
    check(std::abs(a.dielectric.r-1.f/9)<.00001f && a.sheen.r==1 && a.sheenRoughness==.4f &&
          a.anisotropy==.8f && a.rotation==.3f,"glTF extension factors");
    Display display;
    display.start(129,129,true);
    GLint units=0;
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS,&units);
    if(units<24)return 77;
    auto m=scene();
    auto &b=material(m,vec3(.7f),.28f,1);
    quad(b,{0,0,0},{6,0,0},{0,6,0});
    for(auto &v:b.vertices)v.tangent={1,0,0,1};
    Camera c=camera({0,0,4},{0,0,0},30);
    auto &key=m.lighting.lights.emplace_back();
    key.type=gaze::LightType::Directional;
    auto measure=[&](const char *name,int x=64) {
        auto r=createOpenGL(m,{false,true,2});
        auto stats=r->draw(c,129,129,0);
        check(stats.fabric==c.graphics.fabric,"fiber variant");
        vec3 value=r->readRadiance(x,64);
        std::cout<<name<<"  "<<value.r<<"  "<<value.g<<"  "<<value.b<<std::endl;
        check(std::isfinite(length(value)) && min(min(value.r,value.g),value.b)>=0,"invalid response");
        check(glGetError()==GL_NO_ERROR,"GL error");
        return value;
    };
    b.anisotropy=.93f;
    key.direction={-.51f,0,-1};
    auto along=measure("along");
    b.rotation=1.57079633f;
    auto across=measure("across");
    key.direction={0,-.51f,-1};
    auto rotated=measure("rotated light");
    check(along.r>across.r*10 && std::abs(along.r-rotated.r)<.002f,"brushed metal rotation");
    b.metallic=0;b.anisotropy=0;b.tint=vec3(.01f);
    b.sheen={1,0,0};b.sheenRoughness=.8f;
    key.direction={-1,0,-.16f};
    auto grazing=measure("sheen");
    check(grazing.r>grazing.g*2 && grazing.g==grazing.b,"tinted sheen");
    b.sheen=vec3(0);b.tint=vec3(1);
    b.subsurface=1;b.diffusionRadius=.1f;b.extinction={10,20,30};
    key.direction={0,0,1};
    b.thickness=.01f;
    auto thin=measure("thin");
    b.thickness=.11f;
    auto thick=measure("thick");
    for(int i=0;i<3;i++)
        check(std::abs(thick[i]/thin[i]-std::exp(-float(i+1)))<.002f,"Beer-Lambert");
    c.graphics.fabric=false;
    check(measure("opaque").r==0,"opaque backlight");
    c.graphics.fabric=true;
    key.type=gaze::LightType::Spot;
    key.position={0,0,-1};key.direction={0,0,1};
    key.inner=.045f;key.outer=.055f;
    c.graphics.diffusion=false;
    auto center=measure("undiffused");
    auto edge=measure("outside beam",70);
    c.graphics.diffusion=true;
    auto softened=measure("diffused");
    auto halo=measure("outside beam with diffusion",70);
    check(center.r>softened.r && halo.r>edge.r && edge.r==0,"spatial scattering");
    key.intensity=0;
    check(measure("no light").r==0,"self illumination");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

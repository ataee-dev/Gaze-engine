#include "SceneKit.hpp"
#include <stb_image_write.h>

using namespace lab;
int main()try {
    Display display;
    display.start(65,65,true);
    GLint units=0;
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS,&units);
    if(units<21)return 77;
    auto m=scene();
    auto &key=m.lighting.lights.emplace_back();
    key.type=gaze::LightType::Directional;
    auto &b=material(m,vec3(.2f),.5f,.2f);
    quad(b,{0,0,0},{8,0,0},{0,8,0});
    for(auto &v:b.vertices)v.tangent={1,0,0,1};
    auto pixel=[&](unsigned char red,unsigned char green,unsigned char blue){
        unsigned char rgb[]={red,green,blue};
        auto &image=m.images.emplace_back();
        auto append=[](void *dst,void *src,int size) {
            auto &v=static_cast<Image*>(dst)->bytes;
            auto p=static_cast<unsigned char*>(src);
            v.insert(v.end(),p,p+size);
        };
        if(!stbi_write_png_to_func(append,&image,1,1,3,rgb,3))throw std::runtime_error("texture");
        return int(m.images.size()-1);
    };
    auto measure=[&](const char *name) {
        Settings s{true,true,0};
        s.coating=true;
        auto r=createOpenGL(m,s);
        Camera c=camera({0,0,4},{0,0,0},30);
        auto stats=r->draw(c,65,65,0);
        if(!stats.layeredCoat)throw std::runtime_error("coating unavailable");
        float value=r->readRadiance(32,32).r;
        std::cout<<name<<"  "<<value<<std::endl;
        if(!std::isfinite(value) || value<0)throw std::runtime_error("invalid coat lobe");
        return value;
    };
    float base=measure("base");
    b.coat=1;
    b.coatRoughness=.35f;
    float smooth=measure("coat");
    b.coatWeightMap=pixel(0,255,255);
    float masked=measure("zero red weight");
    b.coatWeightMap=-1;
    b.coatRoughMap=pixel(255,128,255);
    float narrow=measure("half roughness");
    b.coatNormalMap=pixel(195,128,234);
    float disturbed=measure("coat normal");
    b.coatNormalScale=0;
    float flat=measure("zero normal scale");
    if(std::abs(masked-base)>.001f || smooth<=base || narrow<=smooth*2 ||
       disturbed>=smooth || std::abs(narrow-flat)>.001f)
        throw std::runtime_error("clearcoat maps are not independent");
    key.intensity=0;
    b.flakeCoverage=.65f;
    if(measure("unlit flakes")!=0)throw std::runtime_error("paint emitted light");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

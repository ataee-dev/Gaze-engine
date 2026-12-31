#include "SceneKit.hpp"
#include "DirectionalAlbedo.hpp"
#include <stb_image_write.h>

using namespace lab;
using namespace gaze;
namespace {
void require(bool ok,const char *msg) { if(!ok)throw std::runtime_error(msg); }
int pixel(Map &m,std::array<unsigned char,4> p) {
    auto &data=m.images.emplace_back().bytes;
    auto add=[](void *dst,void *src,int n){
        auto &v=*static_cast<std::vector<unsigned char>*>(dst);
        auto b=static_cast<unsigned char*>(src);
        v.insert(v.end(),b,b+n);
    };
    require(stbi_write_png_to_func(add,&data,1,1,4,p.data(),4)!=0,"fixture PNG");
    return int(m.images.size()-1);
}
vec3 measure(Map &m,bool energy,vec3 eye={0,0,3}) {
    auto r=createOpenGL(m,{true,true,0});
    auto c=camera(eye,vec3(0),16);
    c.graphics.multipleScattering=energy;
    c.graphics.clustered=false;
    r->draw(c,9,9,0);
    return r->readRadiance(4,4);
}
void furnace() {
    Map m=scene();
    auto &b=material(m,vec3(1));
    quad(b,{0,0,0},{16,0,0},{0,16,0});
    // Independent cosine integral of the shader over the full upper hemisphere.
    constexpr int count=4096;
    for(int i=0;i<count;++i) {
        float z=(i+.5f)/count,phi=2.39996323f*i,r=std::sqrt(1-z*z);
        Light l;
        l.type=LightType::Directional;
        l.direction=-vec3(r*cos(phi),r*sin(phi),z);
        l.intensity=6.283185307f/count;
        m.lighting.lights.push_back(l);
    }
    for(float rough:{.32f,.58f,.8f,1.f})for(float metal:{0.f,1.f}) {
        b.roughness=rough;
        b.metallic=metal;
        for(float angle:{0.f,1.f}) {
            vec3 eye=vec3(sin(angle),0,cos(angle))*3.f;
            float on=measure(m,true,eye).x;
            float off=measure(m,false,eye).x;
            std::cout<<"roughness "<<rough<<" metal "<<metal<<" angle "<<angle
                     <<" single "<<off<<" compensated "<<on<<'\n';
            require(std::isfinite(on) && std::abs(on-1.f)<.025f,"white furnace energy");
        }
    }
}
void textureTest(bool drive) {
    Map m=scene();
    m.outdoor=drive;
    auto &light=m.lighting.lights.emplace_back();
    light.type=LightType::Directional;
    light.direction={-.7f,0,-1};
    light.intensity=3;
    auto &b=material(m,vec3(1),1,1);
    quad(b,{0,0,0},{16,0,0},{0,16,0});
    for(auto &v:b.vertices)v.tangent={1,0,0,1};
    b.color=pixel(m,{128,128,128,255});
    b.mr=pixel(m,{17,166,63,255});
    vec3 encoded=measure(m,true);
    b.color=b.mr=-1;
    b.tint=vec3(.2158605f);
    b.roughness=166.f/255.f;
    b.metallic=63.f/255.f;
    auto constant=measure(m,true);
    std::cout<<"drive "<<drive<<" sRGB with linear MR "<<encoded.r<<" reference "<<constant.r<<'\n';
    require(length(encoded-constant)<.004f,"texture channels or transfer");
    b.normal=pixel(m,{25,128,204,255});
    require(length(measure(m,true)-constant)>.02f,"normal map ineffective");
    b.normalScale=0;
    require(length(measure(m,true)-constant)<.001f,"normal scale");
    b.occlusion=pixel(m,{0,255,255,255});
    require(length(measure(m,true)-constant)<.001f,"AO attenuated direct light");
    m.lighting.lights.clear();
    m.lighting.ambient=1;
    vec3 dark=measure(m,true);
    b.strength=0;
    require(length(dark)<.001f && length(measure(m,true))>.001f,"AO indirect response");
}
}
int main()try {
    Display display;
    display.start(32,32,true);
    for(auto v:directionalAlbedo())require(v.x>=0 && v.y>=0 && v.x+v.y<1.002f,"LUT energy");
    furnace();
    textureTest(false);
    textureTest(true);
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

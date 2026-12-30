#include "SceneKit.hpp"
#include <fstream>
#include <iomanip>
#include <stb_image_write.h>
using namespace lab;
void check(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path out(argv[1]);
    fs::create_directories(out);
    Display display;
    display.start(193,113,true);
    Map imported("tests/photometry/volume.gltf");
    auto &b=imported.batches.at(0);
    check(b.ior==1.43f && b.transmission==.84f && b.thickness==.14f &&
          length(b.extinction+glm::log(vec3(.25f,.64f,1.f))/.2f)<1.e-5f,"volume import");
    check(b.transmissionMap==0 && b.thicknessMap==0 && b.views[size_t(gaze::Slot::Thickness)].offset.x==.25f,
          "volume texture views");
    auto m=scene();
    auto &bg=material(m,vec3(1));
    bg.unlit=true;
    quad(bg,{0,0,-1},{6,0,0},{0,4,0});
    auto &front=material(m,vec3(1),.06f);
    front.transmission=1;
    front.materialId=1;
    front.extinction={4,2,.75f};
    quad(front,{0,0,0},{4,0,0},{0,3,0});
    auto edit=gaze::MaterialEdit::from(front);
    auto c=camera({0,0,3},{0,0,0},32);
    c.graphics.transmission=true;
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"attenuation.csv");
    log<<"case,ior,metres,red,green,blue,error\n";
    for(float ior:{1.f,1.33f,1.5f,2.4f})for(float depth:{0.f,.1f,.2f,.4f}) {
        edit.ior=ior;edit.thickness=depth;
        r->materials({edit});
        auto s=r->draw(c,193,113,0);
        auto rgb=r->readRadiance(96,56);
        float f=(ior-1)/(ior+1);f*=f;
        vec3 tr=glm::exp(-edit.extinction*depth);
        auto expected=(1-f)*(1-f)*tr/(1.f-f*f*tr*tr);
        float err=length(expected-rgb);
        log<<"ior"<<ior<<"-d"<<depth<<','<<ior<<','<<depth<<','<<rgb.r<<','<<rgb.g<<','<<rgb.b<<','<<err<<std::endl;
        check(err<.002f && s.transmissionSamples==20,"slab attenuation or Fresnel");
    }
    r.reset();
    // Import both scalar maps from a single image. The factor and thickness
    // are sampled from different channels and at different transformed UVs.
    auto &g=m.batches.back();
    static_cast<Material&>(g)=b;
    g.ior=1.f;g.dielectric=vec3(0);g.tint=vec3(1);
    g.extinction=vec3(2);g.thickness=.4f;
    g.views[size_t(gaze::Slot::Transmission)].sampler.magFilter=9728;
    g.views[size_t(gaze::Slot::Thickness)].sampler.magFilter=9728;
    for(auto &v:g.vertices)v.uv={.375f,.5f};
    m.images=imported.images;
    r=createOpenGL(m,{false,true,2});
    r->draw(c,193,113,0);
    auto sample=r->readRadiance(96,56);
    float model=.84f*(128.f/255.f)*std::exp(-.4f*2.f*(64.f/255.f));
    std::cout<<"Mapped throughput "<<sample.r<<" expected "<<model<<std::endl;
    check(length(sample-vec3(model))<.003f,"independent channel sample");
    c.graphics.quality=0;
    check(!r->draw(c,193,113,0).transmissionSamples,"Low should not trace transmission");
    c.graphics.quality=1;
    check(r->draw(c,193,113,0).transmissionSamples==12,"Medium cone budget");
    c.graphics.transmission=false;
    check(!r->draw(c,193,113,0).transmissionSamples,"Disable optics");
    check(glGetError()==GL_NO_ERROR,"volume GL state");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

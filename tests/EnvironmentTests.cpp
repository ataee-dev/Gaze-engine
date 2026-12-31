#include "SceneKit.hpp"
using namespace lab;
int main()try {
    Display display;
    display.start(65,65,true);
    GLint units=0;
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS,&units);
    if(units<18)return 77;
    Map m=scene();
    m.lighting.ambient=1;
    auto &wall=material(m,vec3(1),.06f,1);
    quad(wall,vec3(0),{8,0,0},{0,8,0});
    auto c=camera({0,0,4},{0,0,0},30);
    c.graphics.filteredIBL=true;
    c.graphics.multipleScattering=true;
    float previous=0;
    for(float rough:{.06f,.55f,1.f}) {
        wall.roughness=rough;
        auto r=createOpenGL(m,{true,true,0});
        vec3 first(0);
        float mean=0,square=0;
        for(int i=0;i<=24;i++) {
            c.graphics.environmentYaw=6.283185307f*i/24;
            auto stats=r->draw(c,65,65,0);
            if(!stats.filteredIBL)throw std::runtime_error("IBL fallback");
            auto p=r->readRadiance(32,32);
            if(!i)first=p;
            if(i==24) {
                if(distance(p,first)>.001f)throw std::runtime_error("environment wrap mismatch");
                break;
            }
            float l=dot(p,vec3(.2126,.7152,.0722));
            if(!std::isfinite(l) || l<0)throw std::runtime_error("nonphysical radiance");
            mean+=l/24;
            square+=l*l/24;
        }
        float deviation=std::sqrt(std::max(0.f,square-mean*mean));
        std::cout<<"roughness "<<rough<<" mean "<<mean<<" deviation "<<deviation<<std::endl;
        if(mean<=0 || (previous>0 && deviation>=previous))
            throw std::runtime_error("roughness filter did not reduce angular contrast");
        previous=deviation;
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

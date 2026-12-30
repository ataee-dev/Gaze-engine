#include "Map.hpp"
#include "Transport.hpp"
#include <iostream>
#include <stdexcept>
using namespace gaze;
void check(bool valid,const char *why) { if(!valid)throw std::runtime_error(why); }
int main(int argc,char **argv) try {
    if(argc!=3)return 2;
    Map m(argv[1]);
    Transport scene(m);
    auto hit=scene.trace({0,2,1},{0,0,-1});
    check(hit.face>=0 && hit.distance==3.5f,"back wall distance");
    check(scene.trace({0,2,1},{0,0,1}).face<0,"open front");
    auto first=bake(m,{16,96,1,6});
    auto fourth=bake(m,{16,96,4,6});
    glm::vec3 a(0),b(0),left(0),right(0);
    int shadow=0;
    for(size_t i=0;i<fourth.pixels.size();++i) {
        auto &px=fourth.pixels[i];
        check(px.direct==first.pixels[i].direct,"direct term changed with bounce count");
        if(px.direct.x==0 && px.indirect.x>.05f)++shadow;
        a+=glm::vec3(first.pixels[i].indirect);
        b+=glm::vec3(px.indirect);
        auto &t=scene.faces()[i/256];
        unsigned u=i%16,v=i/16%16;
        if(i/256<2 && u+v<16) {
            glm::vec3 p=t.origin+(float(u)*t.u+float(v)*t.v)/15.f;
            if(p.x<-2.9f)left+=glm::vec3(px.indirect);
            if(p.x>2.9f)right+=glm::vec3(px.indirect);
        }
    }
    std::cout<<"1-bounce sum "<<a.r<<" 4-bounce sum "<<b.r<<" lit shadow texels "<<shadow
             <<" left R/G "<<left.r/left.g<<" right G/R "<<right.g/right.r<<'\n';
    check(shadow>0 && b.r>a.r && b.r<2.6f*a.r,"indirect energy");
    check(left.r>left.g*1.25f && right.g>right.r*1.25f,"missing color bleed");
    fourth.save(argv[2]);
    auto decoded=Lightmap::read(argv[2],m);
    check(fourth.pixels==decoded.pixels,"persistence");
    m.lighting.lights.at(0).intensity*=2;
    bool stale=false;
    try{Lightmap::read(argv[2],m);}catch(const std::runtime_error &){stale=true;}
    check(stale,"accepted stale lighting");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

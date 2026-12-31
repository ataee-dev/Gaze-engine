#include "Office.hpp"
int main() try {
    lab::Office office;
    auto field=lab::Office::grid();
    auto sample=[&](float opening,float x) {
        office.move(opening,x);
        field.update(office.map);
        vec3 energy(0);
        int relocated=0;
        for(auto &probe:field.probes) {
            if(probe.position.w==2)++relocated;
            if(probe.position.z<-.6f || probe.position.w==0)continue;
            for(auto lobe:probe.lobes)energy+=vec3(lobe);
        }
        if(!relocated)throw std::runtime_error("No relocation");
        std::cout<<"door "<<opening<<" offset "<<x<<" front room red "<<energy.r<<" relocated "<<relocated<<'\n';
        return energy;
    };
    vec3 a=sample(0,-1), b=sample(0,1),c=sample(1,0),d=sample(1,1.5f);
    if(length(a-b)>.001f || c.r<1.10f*a.r || std::abs(d.r-c.r)<.01f*c.r)
        throw std::runtime_error("Door visibility or dynamic response");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

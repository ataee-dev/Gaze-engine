#include "ProbeField.hpp"
#include "Transport.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <thread>

namespace gaze {
using namespace glm;
namespace {
constexpr int N=Probe::side;
vec3 axis(int f) {
    vec3 a(0);
    a[f/2]=f%2?-1.f:1.f;
    return a;
}
bool relocate(const Transport &world,Probe &probe,vec3 initial,float step) {
    vec3 p=initial;
    for(int attempt=0;attempt<5;++attempt) {
        float closest=1.e20f;
        vec3 move(0);
        bool interior=false;
        for(int i=0;i<6;++i) {
            vec3 ray=axis(i);
            auto hit=world.trace(p,ray);
            if(hit.face<0)continue;
            bool back=dot(world.faces()[hit.face].normal,ray)>0;
            if(back && (!interior || hit.distance<closest)) {
                interior=true;
                closest=hit.distance;
                move=ray*(hit.distance+.08f*step);
            } else if(!interior && hit.distance<.06f*step && hit.distance<closest) {
                closest=hit.distance;
                move=-ray*(.08f*step-hit.distance);
            }
        }
        if(length(move)==0) {
            probe.position={p,attempt?2.f:1.f};
            return true;
        }
        p+=move;
        if(distance(initial,p)>.48f*step)break;
    }
    probe.position={initial,0.f};
    return false;
}
void evaluate(const Transport &world,const Lighting &rig,Probe &probe,vec3 center,float step) {
    if(!relocate(world,probe,center,step))return;
    float weights[6]{};
    for(int f=0;f<6;f++)for(int j=0;j<N;j++)for(int i=0;i<N;i++) {
        vec3 d=axis(f);
        d[(f/2+1)%3]=2*(i+.5f)/N-1;
        d[(f/2+2)%3]=2*(j+.5f)/N-1;
        float inv=1/length(d);
        d*=inv;
        auto hit=world.trace(vec3(probe.position),d);
        probe.distance[(f*N+j)*N+i]=hit.distance;
        vec3 radiance(0);
        if(hit.face>=0) {
            auto &t=world.faces()[hit.face];
            if(dot(t.normal,d)<0) {
                auto p=vec3(probe.position)+hit.distance*d;
                radiance=t.emission+t.reflectance*world.direct(rig,p,t.normal,2)/3.14159265f;
            }
        }
        // Cubemap solid angle and cosine convolution in six cardinal directions.
        for(int k=0;k<3;++k) {
            int lobe=k*2+(d[k]<0);
            float w=std::abs(d[k])*inv*inv*inv;
            probe.lobes[lobe]+=w*vec4(radiance,smoothstep(.03f*step,1.5f*step,hit.distance));
            weights[lobe]+=w;
        }
    }
    for(int i=0;i<6;i++)probe.lobes[i]/=weights[i];
}
}
size_t ProbeField::count() const {
    if(!std::isfinite(spacing) || spacing<=0 || !std::isfinite(dot(origin,origin)) ||
       any(lessThan(shape,ivec3(2))) || any(greaterThan(shape,ivec3(128))) ||
       shape.x*shape.y*shape.z>32768)throw std::invalid_argument("Invalid irradiance volume");
    return size_t(shape.x)*shape.y*shape.z;
}
void ProbeField::update(const Map &map) {
    map.lighting.validate();
    const Transport world(map);
    probes.assign(count(),Probe{});
    std::atomic<int> next{0};
    std::vector<std::jthread> workers;
    for(unsigned i=0;i<std::clamp(std::thread::hardware_concurrency(),1u,8u);++i)
        workers.emplace_back([&]{
            while(true) {
                int k=next.fetch_add(1);
                if(size_t(k)>=probes.size())break;
                vec3 p=origin+spacing*vec3(k%shape.x,k/shape.x%shape.y,k/(shape.x*shape.y));
                evaluate(world,map.lighting,probes[k],p,spacing);
            }
        });
}
}

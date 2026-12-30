#pragma once
#include "Renderer.hpp"
#include <algorithm>
#include <cmath>
#include <span>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>

namespace gaze {
struct PlantingRule {
    uint32_t seed=1;
    float spacing=2;        // minimum horizontal stem distance in metres
    float minUp=.7f;        // minimum cosine of surface inclination
    float minScale=1,maxScale=1;
};
struct Habitat {
    float elevation=0,up=1,density=1;
};
struct Plant {
    uint64_t id;
    glm::vec3 foot;
    float yaw,scale;
    Placement place(int source) const {
        auto m=glm::rotate(glm::translate(glm::mat4(1),foot),yaw,glm::vec3(0,1,0));
        return {source,true,glm::scale(m,glm::vec3(scale)),glm::vec4(1,1,1,0),id};
    }
    bool operator==(const Plant &) const=default;
};

// Stabilize depth ties when streamed cells arrive in different orders.
// Emit all parts of one plant together. IDs are local to one planting layer.
template<class Emit>
void visitPlants(std::span<const Plant> plants,Emit emit) {
    std::vector<const Plant *> ordered;
    ordered.reserve(plants.size());
    for(const auto &p:plants)ordered.push_back(&p);
    auto before=[](const Plant *a,const Plant *b){return a->id<b->id;};
    if(!std::is_sorted(ordered.begin(),ordered.end(),before))
        std::sort(ordered.begin(),ordered.end(),before);
    for(size_t i=1;i<ordered.size();++i)
        if(ordered[i]->id==ordered[i-1]->id)throw std::invalid_argument("Overlapping planting tiles");
    for(auto p:ordered)emit(*p);
}

// Uniform-cell candidates with deterministic priority thinning. The halo is
// independent of tile order. Sample habitat in world space even outside the
// requested half-open rectangle. Return zero density beyond the world edge.
template<class Sampler>
std::vector<Plant> plantTile(glm::vec2 low,glm::vec2 high,PlantingRule rule,Sampler habitat) {
    using namespace glm;
    if(!(rule.minScale>0 && rule.maxScale>=rule.minScale && std::isfinite(rule.maxScale) &&
         rule.spacing>0 && std::isfinite(rule.spacing) && rule.minUp>=0 && rule.minUp<=1 &&
         all(lessThan(low,high))))throw std::invalid_argument("Invalid planting rule or bounds");
    const float pitch=rule.spacing*.70710678f;
    if(!all(lessThan(abs(low/pitch),vec2(1.e6f))) || !all(lessThan(abs(high/pitch),vec2(1.e6f))))
        throw std::invalid_argument("Planting cell coordinate outside supported range");
    ivec2 begin=ivec2(floor(low/pitch))-2,end=ivec2(ceil(high/pitch))+2;
    auto span=end-begin;
    if(size_t(span.x)*span.y>4'194'304)throw std::length_error("Request smaller planting tiles");
    struct Candidate {
        Plant plant{};
        uint32_t priority=0;
    };
    std::vector<Candidate> cells(size_t(span.x)*span.y);
    auto at=[&](int x,int y)->Candidate & {
        return cells[size_t(y-begin.y)*span.x+size_t(x-begin.x)];
    };
    for(int y=begin.y;y<end.y;y++)for(int x=begin.x;x<end.x;x++) {
        uint32_t state=rule.seed^(uint32_t(x)*0x9e3779b9u)^(uint32_t(y)*0x85ebca6bu);
        auto next=[&]() {
            state=state*747796405u+2891336453u;
            auto n=((state>>((state>>28)+4))^state)*277803737u;
            return (n>>22)^n;
        };
        auto unit=[&]() {return float(next()>>8)*(1.f/16777216.f);};
        float u=unit(),v=unit();
        vec2 p=(vec2(x,y)+vec2(u,v))*pitch;
        Habitat h=habitat(p);
        if(!std::isfinite(h.elevation) || !(h.density>=0 && h.density<=1 && h.up>=-1 && h.up<=1))
            throw std::invalid_argument("Invalid plant habitat");
        if(h.up<rule.minUp || unit()>=h.density)continue;
        // Cell coordinates give exact per-source placement identity, even
        // when neighbouring tiles or other layers are not resident.
        uint64_t id=(uint64_t(uint32_t(x+1000001))<<32)|uint32_t(y+1000001);
        auto &c=at(x,y);
        c.priority=next();
        c.plant={id,{p.x,h.elevation,p.y},unit()*6.283185307f,mix(rule.minScale,rule.maxScale,unit())};
    }
    std::vector<Plant> result;
    for(int y=begin.y+2;y<end.y-2;y++)for(int x=begin.x+2;x<end.x-2;x++) {
        const auto &c=at(x,y);
        auto &plant=c.plant;
        vec2 p(plant.foot.x,plant.foot.z);
        if(!plant.id || any(lessThan(p,low)) || any(greaterThanEqual(p,high)))continue;
        bool accepted=true;
        for(int j=y-2;j<=y+2 && accepted;j++)for(int i=x-2;i<=x+2;i++) {
            const auto &r=at(i,j);
            if(!r.plant.id || r.priority<c.priority || (r.priority==c.priority && r.plant.id<=plant.id))continue;
            vec2 d=p-vec2(r.plant.foot.x,r.plant.foot.z);
            if(dot(d,d)<rule.spacing*rule.spacing){accepted=false;break;}
        }
        if(accepted)result.push_back(plant);
    }
    return result;
}
}

#include "Terrain.hpp"
#include <iostream>
#include <unordered_map>
#include <stdexcept>
using namespace glm;
using namespace gaze;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
uint64_t edge(uint32_t a,uint32_t b) {
    return uint64_t(std::min(a,b))<<32|std::max(a,b);
}
void topology(const GroundMesh &m,int n,const Terrain &field,bool full) {
    std::unordered_map<uint64_t,int> count;
    float area=0;
    for(size_t i=0;i<m.indices.size();i+=3) {
        auto a=m.indices[i],b=m.indices[i+1],c=m.indices[i+2];
        vec3 p=m.vertices.at(a).p,q=m.vertices.at(b).p,r=m.vertices.at(c).p;
        float twice=cross(q-p,r-p).y;
        require(twice>0,"invalid triangle orientation");
        area+=.5f*twice;
        count[edge(a,b)]++;count[edge(a,c)]++;count[edge(b,c)]++;
        if(full) {
            vec3 centre=(p+q+r)/3.f;
            require(std::abs(field.elevation({centre.x,centre.z})-centre.y)<.00001f,"height at face");
        }
    }
    require(area==n*n,"incomplete field");
    for(auto &[key,uses]:count) {
        auto a=m.vertices[key>>32].p,b=m.vertices[uint32_t(key)].p;
        bool outer=(a.x==b.x && (a.x==0 || a.x==n)) || (a.z==b.z && (a.z==0 || a.z==n));
        require(uses==(outer?1:2),"crack or nonmanifold seam");
    }
    for(auto &v:m.vertices) {
        require(std::abs(dot(v.color,vec4(1))-1)<1.e-5f && all(greaterThanEqual(v.color,vec4(0))),"layer normalization");
        require(std::abs(length(v.n)-1)<1.e-5f && v.n.y>0,"terrain normal");
    }
}
}
int main()try {
    constexpr int n=64;
    std::vector<GroundPoint> grid;
    for(int z=0;z<=n;z++)for(int x=0;x<=n;x++)
        grid.push_back({std::sin(.4f*x)*std::cos(.51f*z),{x,z,1,1}});
    std::array<GroundLayer,4> layers;
    layers.fill({0,1,3,.83f});
    Terrain field({0,0},n,1.f,grid,layers);
    auto full=field.mesh({},0);
    require(full.vertices.size()==grid.size() && full.indices.size()==6*n*n,"finest terrain density");
    topology(full,n,field,true);
    size_t nearest=0,farthest=full.indices.size();
    unsigned active=0;
    for(int i=0;i<=100;i++) {
        vec2 eye={-.25f+1.79f*i,32.f+23.f*std::sin(float(i))};
        auto m=field.mesh(eye,6);
        topology(m,n,field,false);
        active+=m.transitions;
        nearest=std::max(nearest,m.indices.size());farthest=std::min(farthest,m.indices.size());
        require(m.indices==field.mesh(eye,6).indices,"non-repeatable selection");
    }
    require(active>0 && nearest>farthest*4,"no terrain adaptation");
    // A diagonal midpoint first appears on the line at distance 6*sqrt(8).
    // Both immediately after activation and at the far side of the ramp its
    // height must agree with the corresponding limiting surface.
    float radius=6*std::sqrt(8.f);
    auto height=[&](float d) {
        auto m=field.mesh({31+d,31},6);
        for(auto &v:m.vertices)if(v.p.x==31 && v.p.z==31)return v.p.y;
        throw std::runtime_error("expected midpoint");
    };
    float parent=.5f*(field.elevation({30,30})+field.elevation({32,32}));
    float first=std::abs(height(radius-.0001f)-parent);
    float last=std::abs(height(.82f*radius+.0001f)-field.elevation({31,31}));
    require(first<1.e-5f && last<1.e-5f,"terrain morph discontinuity");
    std::vector<vec2> contacts{{.25f,16.3f},{28.83f,31.43f},{55,1},{64,64}};
    Terrain anchored({0,0},n,1.f,grid,layers,contacts);
    for(int i=0;i<32;i++) {
        auto m=anchored.mesh({i*11.f,7.f*i},6);
        topology(m,n,anchored,false);
        for(vec2 p:contacts) {
            auto a=min(ivec2(p),ivec2(n-1));
            int corners=0;
            for(auto &v:m.vertices)if((v.p.x==a.x || v.p.x==a.x+1) && (v.p.z==a.y || v.p.z==a.y+1)) {
                require(v.p.y==anchored.elevation({v.p.x,v.p.z}) ||
                        std::abs(v.p.y-anchored.elevation({v.p.x,v.p.z}))<.000001f,"floating anchor");
                ++corners;
            }
            require(corners==4,"missing anchor corners");
        }
    }
    auto bad=[&](unsigned width) {
        try{Terrain invalid({0,0},width,1,grid,layers);}catch(const std::invalid_argument &){return true;}
        return false;
    };
    require(bad(63),"non-dyadic terrain");
    grid[2].weights[0]=-1;
    require(bad(64),"negative layer weight");
    std::cout<<"poses,full_triangles,largest,smallest,morph_vertices,entry_error,exit_error\n"
             <<101<<','<<full.indices.size()/3<<','<<nearest/3<<','<<farthest/3<<','<<active<<','<<first<<','<<last<<'\n';
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

#include "Terrain.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace gaze {
using namespace glm;
Terrain::Terrain(vec2 start,unsigned count,float step,std::vector<GroundPoint> points,
                 std::array<GroundLayer,4> layers,const std::vector<vec2> &contacts):
    origin(start),cells(count),spacing(step),grid(std::move(points)),surfaces(layers) {
    if(!cells || cells>4096 || (cells&(cells-1)) || grid.size()!=size_t(cells+1)*(cells+1) ||
       !(spacing>0 && std::isfinite(spacing*cells)) || !all(lessThan(abs(origin),vec2(1.e20f))))
        throw std::invalid_argument("Invalid terrain grid");
    heightRange=vec2(grid.front().height);
    for(auto &p:grid) {
        float total=dot(p.weights,vec4(1));
        if(!std::isfinite(p.height) || !std::isfinite(total) || total<=0 || any(lessThan(p.weights,vec4(0))))
            throw std::invalid_argument("Invalid terrain sample");
        p.weights/=total;
        heightRange.x=std::min(heightRange.x,p.height);
        heightRange.y=std::max(heightRange.y,p.height);
    }
    // A summed-area table makes contact protection independent of the
    // number of rocks, structures or other props attached to the field.
    if(!contacts.empty()) {
        anchors.resize(grid.size());
        for(auto p:contacts) {
            vec2 q=(p-origin)/spacing;
            if(!all(greaterThanEqual(q,vec2(0))) || !all(lessThanEqual(q,vec2(cells))))
                throw std::invalid_argument("Terrain anchor outside grid");
            auto i=min(uvec2(q),uvec2(cells-1));
            anchors[index(i.x+1,i.y+1)]=1;
        }
        for(unsigned z=1;z<=cells;z++)for(unsigned x=1;x<=cells;x++)
            anchors[index(x,z)]+=anchors[index(x-1,z)]+anchors[index(x,z-1)]-anchors[index(x-1,z-1)];
    }
    for(auto &layer:surfaces)if(!(layer.metres>0 && std::isfinite(layer.metres) &&
       layer.roughness>0 && layer.roughness<=1 && layer.color>=0 && layer.normal>=0))
        throw std::invalid_argument("Invalid terrain material");
}
bool Terrain::pinned(uvec2 p,float edge) const {
    if(anchors.empty())return false;
    int pad=int(std::ceil(edge*2));
    ivec2 lo=max(ivec2(p)-pad,ivec2(0)),hi=min(ivec2(p)+pad,ivec2(cells));
    auto sum=[&](ivec2 a){return anchors[index(a.x,a.y)];};
    return sum(hi)+sum(lo)>sum({lo.x,hi.y})+sum({hi.x,lo.y});
}
Vertex Terrain::sample(unsigned x,unsigned z) const {
    unsigned l=x?x-1:x,r=std::min(x+1,cells),b=z?z-1:z,t=std::min(z+1,cells);
    float dx=(grid[index(r,z)].height-grid[index(l,z)].height)/(spacing*(r-l));
    float dz=(grid[index(x,t)].height-grid[index(x,b)].height)/(spacing*(t-b));
    auto &data=grid[index(x,z)];
    vec2 p=origin+spacing*vec2(x,z);
    return {{p.x,data.height,p.y},normalize(vec3(-dx,1,-dz)),p/surfaces[0].metres,vec4(0),data.weights};
}
float Terrain::elevation(vec2 p) const {
    vec2 uv=clamp((p-origin)/spacing,vec2(0),vec2(cells));
    if(!all(greaterThanEqual(uv,vec2(0))))throw std::invalid_argument("Invalid terrain coordinate");
    auto i=min(uvec2(uv),uvec2(cells-1));
    float x=uv.x-i.x,z=uv.y-i.y;
    float a=grid[index(i.x,i.y)].height,b=grid[index(i.x+1,i.y)].height;
    float c=grid[index(i.x,i.y+1)].height,d=grid[index(i.x+1,i.y+1)].height;
    // The full-resolution triangle diagonal alternates after bisection.
    if((i.x^i.y)&1)return x+z<=1?a+(b-a)*x+(c-a)*z:d+(c-d)*(1-x)+(b-d)*(1-z);
    return x>=z?a+(b-a)*x+(d-b)*z:a+(c-a)*z+(d-c)*x;
}
GroundMesh Terrain::mesh(vec2 eye,float range) const {
    if(!all(lessThan(abs(eye),vec2(1.e20f))) || !(range==0 || (range>=6 && range<=128)))
        throw std::invalid_argument("Invalid terrain refinement range");
    GroundMesh out;
    // A binary triangle tree shares the midpoint test across both sides of
    // each hypotenuse. Child thresholds shrink by sqrt(2), so for range >= 6
    // all parents are fully refined before any child starts to split.
    struct Point {uvec2 p;uint32_t id;};
    std::vector<uint32_t> assigned(grid.size(),UINT32_MAX);
    auto point=[&](uvec2 p,float amount=1.f,uint32_t a=0,uint32_t b=0) {
        auto &id=assigned[index(p.x,p.y)];
        if(id==UINT32_MAX) {
            Vertex v=sample(p.x,p.y);
            if(amount<1) {
                ++out.transitions;
                const auto &l=out.vertices[a],&r=out.vertices[b];
                v.p.y=mix((l.p.y+r.p.y)*.5f,v.p.y,amount);
                v.n=normalize(mix((l.n+r.n)*.5f,v.n,amount));
                v.color=mix((l.color+r.color)*.5f,v.color,amount);
            }
            id=uint32_t(out.vertices.size());
            out.vertices.push_back(v);
        }
        return Point{p,id};
    };
    auto visit=[&](auto &self,Point a,Point b,Point c)->void {
        uvec2 sum=a.p+b.p;
        if(!((sum.x|sum.y)&1)) {
            uvec2 mid=sum/2u;
            float edge=length(vec2(a.p)-vec2(b.p));
            bool anchor=pinned(mid,edge);
            float radius=spacing*range*edge;
            float depth=distance(eye,origin+spacing*vec2(mid));
            if(anchor || !range || depth<radius) {
                float amount=!anchor && range?1-smoothstep(radius*.82f,radius,depth):1;
                auto m=point(mid,amount,a.id,b.id);
                self(self,c,a,m);
                self(self,b,c,m);
                return;
            }
        }
        out.indices.insert(out.indices.end(),{a.id,b.id,c.id});
    };
    auto a=point({0,0}),b=point({cells,cells});
    visit(visit,a,b,point({cells,0}));
    visit(visit,b,a,point({0,cells}));
    return out;
}
Batch ground(std::shared_ptr<const Terrain> field,int source) {
    if(!field)throw std::invalid_argument("Missing heightfield");
    Batch b;
    b.terrain=std::move(field);
    b.transforms.emplace_back(1.f);
    b.source=source;
    b.roughness=b.terrain->layers()[0].roughness;
    b.color=b.terrain->layers()[0].color;
    b.normal=b.terrain->layers()[0].normal;
    auto mesh=b.terrain->mesh(vec2(0),6);
    b.vertices=std::move(mesh.vertices);
    b.indices=std::move(mesh.indices);
    vec2 start=b.terrain->origin,end=start+b.terrain->spacing*b.terrain->cells;
    vec3 lo(start.x,b.terrain->heightRange.x,start.y),hi(end.x,b.terrain->heightRange.y,end.y);
    b.center=(lo+hi)*.5f;
    b.radius=length(hi-lo)*.5f;
    return b;
}
}

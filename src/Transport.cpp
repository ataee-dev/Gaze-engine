#include "Transport.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace gaze {
using namespace glm;
namespace {
constexpr float bias=.0002f;
vec3 reciprocal(vec3 d) {
    for(int k=0;k<3;++k) d[k]=std::abs(d[k])>1.e-24f ? 1.f/d[k] : std::copysign(1.e24f,d[k]);
    return d;
}
}
Transport::Transport(const Map &map) {
    for(const auto &b:map.batches) {
        if(b.indices.size()%3) throw std::invalid_argument("Non-triangular geometry in light transport");
        for(const auto &world:b.transforms) {
            for(size_t i=0;i<b.indices.size();i+=3) {
                auto p=[&](size_t k){return vec3(world*vec4(b.vertices.at(b.indices[i+k]).p,1));};
                auto a=p(0),u=p(1)-a,v=p(2)-a;
                auto n=cross(u,v);
                if(!(dot(n,n)>1.e-14f)) throw std::invalid_argument("Degenerate lightmap triangle");
                n=normalize(n);
                if(dot(n,inverse(transpose(mat3(world)))*b.vertices[b.indices[i]].n)<0)n=-n;
                auto rho=clamp(b.tint*(1-b.metallic)*(vec3(1)-b.dielectric),vec3(0),vec3(1));
                triangles.push_back({a,u,v,n,rho,b.emissive});
            }
        }
    }
    if(triangles.empty()) throw std::invalid_argument("Empty transport scene");
    order.resize(triangles.size());
    std::iota(order.begin(),order.end(),0);
    build(0,int(order.size()));
}
int Transport::build(int begin,int end) {
    vec3 lo(1.e30f),hi(-1.e30f);
    for(int i=begin;i<end;++i) {
        auto &f=triangles[order[i]];
        for(vec3 p:{f.origin,f.origin+f.u,f.origin+f.v}) {lo=min(lo,p);hi=max(hi,p);}
    }
    int id=int(nodes.size());
    nodes.push_back({lo-vec3(1.e-6f),hi+vec3(1.e-6f),begin,end-begin});
    if(end-begin>4) {
        vec3 span=hi-lo;
        int k=span.y>span.x?1:0;
        if(span.z>span[k])k=2;
        int mid=(begin+end)/2;
        auto centroid=[&](int i) {
            auto &t=triangles[i];
            return 3*t.origin[k]+t.u[k]+t.v[k];
        };
        std::nth_element(order.begin()+begin,order.begin()+mid,order.begin()+end,
                         [&](int a,int b){return centroid(a)<centroid(b);});
        nodes[id].left=build(begin,mid);
        nodes[id].right=build(mid,end);
    }
    return id;
}
bool Transport::intersect(int id,vec3 p,vec3 d,vec3 inv,RayHit &hit,bool any) const {
    const auto &node=nodes[id];
    vec3 t0=(node.lo-p)*inv,t1=(node.hi-p)*inv;
    vec3 a=min(t0,t1),b=max(t0,t1);
    if(std::max({a.x,a.y,a.z,0.f})>std::min({b.x,b.y,b.z,hit.distance}))return false;
    if(node.left>=0) {
        bool found=intersect(node.left,p,d,inv,hit,any);
        if(found && any)return true;
        return intersect(node.right,p,d,inv,hit,any) || found;
    }
    bool found=false;
    for(int i=node.first;i<node.first+node.count;++i) {
        int face=order[i];
        const auto &t=triangles[face];
        vec3 h=cross(d,t.v);
        float det=dot(t.u,h);
        if(std::abs(det)<1.e-9f) continue;
        vec3 offset=p-t.origin;
        float u=dot(offset,h)/det;
        if(u<0 || u>1)continue;
        vec3 q=cross(offset,t.u);
        float v=dot(d,q)/det;
        if(v<0 || u+v>1)continue;
        float z=dot(t.v,q)/det;
        if(z>1.e-5f && z<hit.distance) {
            hit={face,z,{u,v}};
            if(any)return true;
            found=true;
        }
    }
    return found;
}
RayHit Transport::trace(vec3 p,vec3 direction,float limit,bool any) const {
    RayHit hit;
    hit.distance=limit;
    intersect(0,p,direction,reciprocal(direction),hit,any);
    return hit;
}
vec3 Transport::direct(const Lighting &rig,vec3 point,vec3 normal,unsigned grid) const {
    vec3 sum(0);
    for(const auto &l:rig.lights) {
        PackedLight gpu(l);
        vec3 axis(gpu.axisOuter),right(gpu.rightWidth),up(gpu.upHeight);
        vec3 offset=l.position-point;
        bool rect=l.type==LightType::Rectangle;
        bool directional=l.type==LightType::Directional;
        float attenuation=1;
        if(!directional && l.range>0) {
            float q=dot(offset,offset)/(l.range*l.range);
            if(q>=1)continue;
            attenuation=1-q*q;
        }
        unsigned n=rect?grid:1;
        for(unsigned j=0;j<n;++j) for(unsigned i=0;i<n;++i) {
            vec3 delta=offset;
            if(rect) delta+=right*l.size.x*((i+.5f)/n-.5f)+up*l.size.y*((j+.5f)/n-.5f);
            float r2=max(.0001f,dot(delta,delta));
            float r=directional?1.e20f:sqrt(r2);
            vec3 wi=directional?-axis:delta/r;
            float weight=dot(normal,wi)*attenuation;
            if(weight<=0)continue;
            if(!directional)weight/=r2+l.radius*l.radius;
            float cosTheta=dot(axis,-wi);
            if(rect) weight*=cosTheta*l.size.x*l.size.y/float(n*n);
            if(l.type==LightType::Spot) {
                float c=clamp((cosTheta-gpu.axisOuter.w)/max(1.e-7f,gpu.params.x-gpu.axisOuter.w),0.f,1.f);
                weight*=c*c;
            }
            if(l.profile>=0)weight*=rig.profiles[l.profile].sample(
                degrees(acos(clamp(cosTheta,-1.f,1.f))),degrees(std::atan2(dot(up,-wi),dot(right,-wi))));
            if(weight>0 && trace(point+bias*normal,wi,r-2*bias,true).face<0)
                sum+=weight*vec3(gpu.powerType);
        }
    }
    return sum;
}
}

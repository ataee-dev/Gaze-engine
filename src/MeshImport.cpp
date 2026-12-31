#include "MeshImport.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <unordered_map>

namespace gaze {
namespace {
using glm::vec2;
using glm::vec3;
using glm::vec4;
vec3 unit(vec3 v,vec3 fallback) {
    float q=dot(v,v);
    return q>1.e-20f && std::isfinite(q)?v/std::sqrt(q):fallback;
}
float angle(vec3 a,vec3 b) {
    return std::atan2(length(cross(a,b)),dot(a,b));
}
uint32_t next(uint32_t c){return c%3==2?c-2:c+1;}
struct Groups {
    std::vector<uint32_t> parent;
    explicit Groups(size_t n):parent(n){std::iota(parent.begin(),parent.end(),0u);}
    uint32_t get(uint32_t k) {
        while(k!=parent[k]) {
            parent[k]=parent[parent[k]];
            k=parent[k];
        }
        return k;
    }
    void join(uint32_t a,uint32_t b) {
        a=get(a);b=get(b);
        parent[std::max(a,b)]=std::min(a,b);
    }
};
// Merge corners only across shared manifold edges passing the crease test.
// A single shared vertex between two unrelated face fans is insufficient.
void smoothGroups(const std::vector<uint32_t> &indices,const std::vector<vec3> &normals,
                  float crease,Groups &groups) {
    if(crease<=0)return;
    std::unordered_map<uint64_t,std::array<uint32_t,3>> edges;
    for(uint32_t c=0;c<indices.size();++c) {
        uint32_t a=indices[c],b=indices[next(c)];
        if(a==b)continue;
        auto &pair=edges[(uint64_t(std::min(a,b))<<32)|std::max(a,b)];
        if(pair[2]<2)pair[pair[2]]=c;
        ++pair[2];
    }
    float threshold=std::cos(glm::radians(crease));
    for(auto &[key,pair]:edges) {
        auto [a,b,n]=pair;
        if(n!=2 || indices[a]!=indices[next(b)])continue;
        if(dot(normals[a/3],normals[b/3])<threshold)continue;
        groups.join(a,next(b));groups.join(next(a),b);
    }
}
unsigned chart(vec3 n) {
    vec3 a=glm::abs(n);
    unsigned k=a.x>a.y?0:1;
    if(a.z>a[k])k=2;
    return k*2+unsigned(n[k]<0);
}
vec2 project(vec3 p,unsigned face,float size) {
    unsigned k=face/2;
    return vec2((face&1)?-p[(k+1)%3]:p[(k+1)%3],p[(k+2)%3])/size;
}
size_t misses(const std::vector<uint32_t> &indices) {
    std::vector<uint32_t> cache;
    size_t result=0;
    for(auto i:indices) {
        auto it=std::find(cache.begin(),cache.end(),i);
        if(it!=cache.end())cache.erase(it);
        else result++;
        cache.insert(cache.begin(),i);
        if(cache.size()>16)cache.pop_back();
    }
    return result;
}
// Traverse each connected patch, preferring a face whose vertices are in a
// 16-entry LRU. Each incidence is retired once, even on a large triangle fan.
void optimize(std::vector<uint32_t> &indices,size_t count) {
    size_t triangles=indices.size()/3;
    std::vector<std::vector<uint32_t>> incident(count);
    for(uint32_t i=0;i<indices.size();i++)incident[indices[i]].push_back(i/3);
    std::vector<uint32_t> cache,order;
    std::vector<bool> emitted(triangles);
    order.reserve(indices.size());
    uint32_t first=0;
    for(size_t i=0;i<triangles;i++) {
        while(emitted[first])++first;
        uint32_t best=first;
        int score=-1;
        for(auto v:cache) {
            auto &list=incident[v];
            while(!list.empty() && emitted[list.back()])list.pop_back();
            if(list.empty())continue;
            uint32_t t=list.back();
            int reuse=0;
            for(int j=0;j<3;j++)
                reuse+=std::find(cache.begin(),cache.end(),indices[3*t+j])!=cache.end();
            if(reuse>score){best=t;score=reuse;}
        }
        emitted[best]=true;
        for(int j=0;j<3;j++) {
            auto v=indices[3*best+j];
            auto it=std::find(cache.begin(),cache.end(),v);
            if(it!=cache.end())cache.erase(it);
            cache.insert(cache.begin(),v);
            if(cache.size()>16)cache.pop_back();
            order.push_back(v);
        }
    }
    if(misses(order)<misses(indices))indices.swap(order);
}
}
std::vector<uint32_t> prepareMesh(Batch &batch,const MeshImport &options,bool normals,bool uv,bool tangents) {
    auto &source=batch.vertices;
    auto &index=batch.indices;
    if(!(options.creaseDegrees>=0 && options.creaseDegrees<=180 && options.uvUnits>=0 &&
         std::isfinite(options.uvUnits)) || index.size()%3 || index.size()>UINT32_MAX || source.size()>UINT32_MAX)
        throw std::invalid_argument("Invalid mesh processing options or topology");
    if(index.empty())return {};
    const bool projectUV=!uv && options.uvUnits>0;
    const bool buildT=options.tangents && (!tangents || !normals || projectUV);
    if(buildT && !(uv || projectUV))throw std::invalid_argument("Tangent generation requires UV0 or a projection scale");
    Groups groups(normals?0:index.size());
    std::vector<vec3> face(index.size()/3),smooth(normals?0:index.size(),vec3(0));
    std::vector<float> weight(index.size());
    for(uint32_t i=0;i<index.size();i++) {
        auto p=source.at(index[i]).p;
        auto a=source.at(index[next(i)]).p-p,b=source.at(index[next(next(i))]).p-p;
        if(i%3==0)face[i/3]=unit(cross(a,b),{0,0,1});
        weight[i]=angle(a,b);
    }
    if(!normals) {
        smoothGroups(index,face,options.creaseDegrees,groups);
        for(uint32_t i=0;i<index.size();i++)smooth[groups.get(i)]+=face[i/3]*weight[i];
    }
    std::unordered_map<uint64_t,uint32_t> remap;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> original;
    std::vector<vec3> tangentsU,tangentsV;
    for(uint32_t i=0;i<index.size();i+=3) {
        unsigned side=projectUV?chart(face[i/3]):0;
        std::array<Vertex,3> corners;
        for(unsigned j=0;j<3;j++) {
            auto &v=corners[j];
            v=source[index[i+j]];
            if(!normals) {
                v.n=unit(smooth[groups.get(i+j)],face[i/3]);
                v.tangent=vec4(0);
            }
            if(projectUV) {
                v.uv=project(v.p,side,options.uvUnits);
                v.tangent=vec4(0);
            }
        }
        vec3 u(0),v(0);
        bool mirrored=false;
        if(buildT) {
            auto d1=corners[1].p-corners[0].p,d2=corners[2].p-corners[0].p;
            auto q1=corners[1].uv-corners[0].uv,q2=corners[2].uv-corners[0].uv;
            float det=q1.x*q2.y-q2.x*q1.y;
            mirrored=det<0;
            if(std::abs(det)>1.e-12f) {
                u=unit((d1*q2.y-d2*q1.y)/det,vec3(0));
                v=unit((d2*q1.x-d1*q2.x)/det,vec3(0));
            }
        }
        for(unsigned j=0;j<3;j++) {
            uint32_t old=index[i+j];
            uint64_t group=normals?old:groups.get(i+j);
            uint64_t key=group*16+side*2+unsigned(mirrored);
            auto [entry,added]=remap.emplace(key,uint32_t(vertices.size()));
            if(added) {
                original.push_back(old);
                vertices.push_back(corners[j]);
                if(buildT){tangentsU.emplace_back(0);tangentsV.emplace_back(0);}
            }
            auto at=entry->second;
            if(buildT) {
                tangentsU[at]+=u*weight[i+j];
                tangentsV[at]+=v*weight[i+j];
            }
            index[i+j]=at;
        }
    }
    if(buildT)for(size_t i=0;i<vertices.size();i++) {
        auto n=unit(vertices[i].n,{0,0,1});
        vec3 axis=std::abs(n.z)<.9f?vec3(0,0,1):vec3(0,1,0);
        auto u=unit(tangentsU[i]-n*dot(n,tangentsU[i]),normalize(cross(axis,n)));
        vertices[i].tangent=vec4(u,dot(cross(n,u),tangentsV[i])<0?-1.f:1.f);
    }
    if(options.optimize && batch.alphaMode!=AlphaMode::Blend)optimize(index,vertices.size());
    // Pack by first use after triangle ordering. Preserve winding and every attribute.
    std::vector<uint32_t> out,where(vertices.size(),UINT32_MAX);
    source.clear();
    for(auto &k:index) {
        if(where[k]==UINT32_MAX) {
            where[k]=uint32_t(source.size());source.push_back(vertices[k]);out.push_back(original[k]);
        }
        k=where[k];
    }
    return out;
}
}

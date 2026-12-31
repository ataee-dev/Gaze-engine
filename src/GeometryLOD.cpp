#include "GeometryLOD.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <unordered_map>

namespace gaze {
namespace {
using glm::vec3;
struct Group {
    vec3 sum{0};
    uint32_t count=0,representative=0;
    float best=1.e30f;
};
uint64_t edge(uint32_t a,uint32_t b) {
    return uint64_t(std::min(a,b))<<32|std::max(a,b);
}
struct Cluster {
    std::vector<uint32_t> parent;
    explicit Cluster(size_t n):parent(n){std::iota(parent.begin(),parent.end(),0u);}
    uint32_t find(uint32_t i) {
        while(i!=parent[i]){parent[i]=parent[parent[i]];i=parent[i];}
        return i;
    }
    void join(uint32_t a,uint32_t b) {
        a=find(a);b=find(b);
        parent[std::max(a,b)]=std::min(a,b);
    }
};
}
void generateLevels(Batch &b,unsigned requested) {
    if(requested>5 || b.indices.size()%3 || b.vertices.size()>=UINT32_MAX)
        throw std::invalid_argument("Invalid LOD request");
    b.levels.clear();
    if(!requested || b.indices.size()<72 || b.radius<=0 || b.alphaMode==AlphaMode::Blend ||
       b.heightMode==HeightMode::Displaced)return;
    const auto &v=b.vertices;
    std::vector<bool> locked(v.size());
    std::unordered_map<uint64_t,uint32_t> edges;
    for(size_t i=0;i<b.indices.size();i+=3) {
        for(int j=0;j<3;j++) {
            auto a=b.indices[i+j],c=b.indices[i+(j+1)%3];
            if(a>=v.size() || c>=v.size())throw std::out_of_range("LOD index outside vertex array");
            ++edges[edge(a,c)];
        }
    }
    // Preserve open boundaries, material cuts, UV seams and nonmanifold edges.
    for(auto &[key,count]:edges)if(count!=2) {
        locked[key>>32]=true;locked[uint32_t(key)]=true;
    }
    for(unsigned level=0;level<requested;level++) {
        float step=b.radius*float(1u<<level)/48.f;
        Cluster clusters(v.size());
        for(auto &[key,count]:edges) {
            uint32_t a=uint32_t(key>>32),c=uint32_t(key);
            if(locked[a] || locked[c] || dot(v[a].n,v[c].n)<.88f || v[a].tangent.w!=v[c].tangent.w)continue;
            if(glm::round((v[a].p-b.center)/step)==glm::round((v[c].p-b.center)/step))
                clusters.join(a,c);
        }
        std::vector<Group> groups(v.size());
        for(uint32_t i=0;i<v.size();i++) {
            auto &g=groups[clusters.find(i)];
            g.sum+=v[i].p;++g.count;
        }
        for(uint32_t i=0;i<v.size();i++) {
            auto &g=groups[clusters.find(i)];
            float distance=glm::distance(v[i].p,g.sum/float(g.count));
            if(distance<g.best){g.best=distance;g.representative=i;}
        }
        // Reject collapses that flip a surviving triangle or collapse its
        // area away from an edge. Try the remaining groups at this scale.
        auto index=[&](uint32_t i){return groups[clusters.find(i)].representative;};
        auto normal=[&](uint32_t a,uint32_t c,uint32_t d) {
            return cross(v[c].p-v[a].p,v[d].p-v[a].p);
        };
        bool safe=false;
        for(int iteration=0;iteration<4 && !safe;iteration++) {
            safe=true;
            for(size_t k=0;k<b.indices.size();k+=3) {
                auto i=b.indices[k],j=b.indices[k+1],l=b.indices[k+2];
                auto a=index(i),c=index(j),d=index(l);
                if(a==c || c==d || d==a || (a==i && c==j && d==l))continue;
                if(dot(normal(a,c,d),normal(i,j,l))>0)continue;
                for(uint32_t original:{i,j,l})groups[clusters.find(original)].best=-1;
                safe=false;
            }
            if(!safe) {
                std::vector<uint32_t> roots(v.size());
                for(uint32_t i=0;i<v.size();i++)roots[i]=clusters.find(i);
                for(uint32_t i=0;i<v.size();i++)if(groups[roots[i]].best<0) {
                    clusters.parent[i]=i;groups[i].representative=i;
                }
            }
        }
        if(!safe)continue;
        IndexLevel out;
        for(uint32_t i=0;i<v.size();i++)
            out.error=std::max(out.error,glm::distance(v[i].p,v[index(i)].p));
        for(size_t i=0;i<b.indices.size();i+=3) {
            auto a=index(b.indices[i]),c=index(b.indices[i+1]),d=index(b.indices[i+2]);
            if(a!=c && c!=d && d!=a)out.indices.insert(out.indices.end(),{a,c,d});
        }
        size_t previous=b.levels.empty()?b.indices.size():b.levels.back().indices.size();
        if(out.indices.size()>=12 && out.indices.size()<previous*9/10 &&
           (b.levels.empty() || out.error>b.levels.back().error))b.levels.push_back(std::move(out));
    }
}
}

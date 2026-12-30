#pragma once
#include "Map.hpp"
#include <stdexcept>
#include <unordered_map>

namespace gaze {
// Uniform, indexed subdivision in object space. Sharing an edge midpoint
// preserves continuity across primitives that share positions and UVs.
inline void subdivide(Batch &batch,unsigned levels) {
    if(batch.indices.size()%3 || levels>9)throw std::invalid_argument("Invalid height mesh");
    size_t triangles=batch.indices.size()/3;
    for(unsigned i=0;i<levels;i++) {
        if(triangles>262144)throw std::length_error("Height patch exceeds one million triangles");
        triangles*=4;
    }
    for(unsigned i=0;i<levels;i++) {
        std::unordered_map<uint64_t,uint32_t> edges;
        auto half=[&](uint32_t a,uint32_t b) {
            if(b<a)std::swap(a,b);
            uint64_t key=uint64_t(a)<<32|b;
            auto [entry,added]=edges.emplace(key,uint32_t(batch.vertices.size()));
            if(added) {
                auto &u=batch.vertices.at(a),&v=batch.vertices.at(b);
                Vertex m;
                m.p=(u.p+v.p)*.5f;
                auto normal=u.n+v.n;
                m.n=glm::dot(normal,normal)>1.e-12f?glm::normalize(normal):u.n;
                m.uv=(u.uv+v.uv)*.5f;
                m.uv1=(u.uv1+v.uv1)*.5f;
                m.color=(u.color+v.color)*.5f;
                m.tangent=(u.tangent+v.tangent)*.5f;
                m.lightUV=(u.lightUV+v.lightUV)*.5f;
                batch.vertices.push_back(m);
            }
            return entry->second;
        };
        std::vector<uint32_t> next;
        next.reserve(4*batch.indices.size());
        for(size_t k=0;k<batch.indices.size();k+=3) {
            auto a=batch.indices[k],b=batch.indices[k+1],c=batch.indices[k+2];
            auto ab=half(a,b),bc=half(b,c),ca=half(c,a);
            next.insert(next.end(),{a,ab,ca,ab,b,bc,ca,bc,c,ab,bc,ca});
        }
        batch.indices.swap(next);
    }
}
}

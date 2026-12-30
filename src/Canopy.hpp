#pragma once
#include "Map.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace gaze {
// Input consists of independent four-corner crown planes with the left
// edge first, then the right edge, top to bottom. Keep the same UV domain
// and fixed world orientation for all strip counts.
inline void crownStrips(Batch &b,const std::array<float,3> &errors) {
    if(b.vertices.empty() || b.vertices.size()%4 || !b.levels.empty() ||
       b.indices.size()!=6*(b.vertices.size()/4) ||
       !(errors[0]>0 && errors[1]>errors[0] && errors[2]>errors[1]))
        throw std::invalid_argument("Invalid canopy planes or LOD errors");
    for(size_t j=0;j<b.vertices.size()/4;j++) {
        size_t k=6*j;
        for(auto corner:{0,2,1,2,3,1})
            if(b.indices[k++]!=4*j+corner)throw std::invalid_argument("Unexpected crown topology");
    }
    auto original=std::move(b.vertices);
    b.vertices.clear();b.indices.clear();
    for(float error:errors)b.levels.push_back({error,{}});
    for(size_t k=0;k<original.size();k+=4) {
        auto base=uint32_t(b.vertices.size());
        for(int y=0;y<=8;y++)for(int x=0;x<2;x++) {
            float t=y/8.f;
            const auto &a=original[k+2*x],&z=original[k+2*x+1];
            auto v=a;
            v.p=glm::mix(a.p,z.p,t);
            v.n=glm::mix(a.n,z.n,t);
            if(glm::dot(v.n,v.n)<1.e-10f)v.n=a.n;
            v.uv=glm::mix(a.uv,z.uv,t);
            v.uv1=glm::mix(a.uv1,z.uv1,t);
            v.color=glm::mix(a.color,z.color,t);
            v.tangent=glm::mix(a.tangent,z.tangent,t);
            v.lightUV=glm::mix(a.lightUV,z.lightUV,t);
            b.vertices.push_back(v);
        }
        auto strip=[&](std::vector<uint32_t> &indices,uint32_t step) {
            for(uint32_t y=0;y<8;y+=step) {
                uint32_t i=base+2*y,j=i+2*step;
                indices.insert(indices.end(),{i,i+1,j,i+1,j+1,j});
            }
        };
        strip(b.indices,1);
        for(int i=0;i<3;i++)strip(b.levels[i].indices,2u<<i);
    }
}
// The two driving projects share the same Vesper conifer mesh and scale.
// Called once during scene assembly, before uploading static mesh storage.
inline void prepareConifers(Map &map) {
    for(auto &b:map.batches) {
        if(b.response==Response::Bark)b.foliage={1.01f,.026f};
        if(b.response!=Response::Foliage)continue;
        b.foliage={1.01f,.026f};
        b.faces=Faces::Both;
        b.thickness=.0006f;b.extinction={2100,1400,3200};b.subsurface=.52f;
        crownStrips(b,{.0026f,.009f,.03f});
    }
}
}

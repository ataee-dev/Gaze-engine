#pragma once
#include "Lighting.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

namespace gaze {
// Compressed ranges. offsets[cluster..cluster+1] delimit indices into the
// same array. The list preserves input order so the exhaustive path is an oracle.
struct Clusters {
    static constexpr int tile=64, layers=24;
    static constexpr float nearPlane=.09f,farPlane=1400.f;
    int nx=0,ny=0;
    uint32_t peak=0;
    std::vector<uint32_t> offsets;
    size_t cells() const { return size_t(nx)*ny*layers; }
    static int slice(float z) {
        float a=std::log(std::max(z,nearPlane)/nearPlane)/std::log(farPlane/nearPlane);
        return std::clamp(int(a*layers),0,layers-1);
    }
    bool build(std::span<const PackedLight> lights,glm::mat4 vp,int w,int h,size_t byteLimit) {
        nx=(w+tile-1)/tile;
        ny=(h+tile-1)/tile;
        peak=0;
        size_t count=cells();
        offsets.clear();
        if(count+1>byteLimit/4)return false;
        offsets.resize(count+1,0);
        struct Range { int x0,x1,y0,y1,z0,z1; uint32_t id; };
        std::vector<Range> ranges;
        auto rows=glm::transpose(vp);
        glm::vec3 scale(glm::length(glm::vec3(rows[0])),glm::length(glm::vec3(rows[1])),
                        glm::length(glm::vec3(rows[3])));
        size_t words=count+1;
        for(uint32_t i=0;i<lights.size();++i) {
            const auto &l=lights[i];
            Range r{0,nx-1,0,ny-1,0,layers-1,i};
            float radius=l.positionRange.w;
            if(radius>0 && l.powerType.w!=0) {
                auto p=vp*glm::vec4(glm::vec3(l.positionRange),1);
                // Bound each row separately, then divide interval endpoints.
                // This covers off-axis, jittered and reflected projections.
                auto e=radius*scale+glm::vec3(.00025f);
                float z0=p.w-e.z,z1=p.w+e.z;
                if(z1<nearPlane || z0>farPlane)continue;
                r.z0=slice(z0);r.z1=slice(z1);
                z0=std::max(nearPlane,z0);
                auto project=[&](float a,float extent,int pixels,int &lo,int &hi) {
                    float l=std::min((a-extent)/z0,(a-extent)/z1);
                    float u=std::max((a+extent)/z0,(a+extent)/z1);
                    if(l>1 || u< -1)return false;
                    int last=hi;
                    lo=std::clamp(int(((std::max(-1.f,l)+1)*.5f*pixels-.01f)/tile),0,last);
                    hi=std::clamp(int(((std::min(1.f,u)+1)*.5f*pixels+.01f)/tile),0,last);
                    return true;
                };
                if(!project(p.x,e.x,w,r.x0,r.x1)||!project(p.y,e.y,h,r.y0,r.y1))continue;
            }
            words+=size_t(r.x1-r.x0+1)*(r.y1-r.y0+1)*(r.z1-r.z0+1);
            if(words>byteLimit/4) {offsets.clear();return false;}
            ranges.push_back(r);
        }
        auto visit=[&](const Range &r,auto fn) {
            for(int z=r.z0;z<=r.z1;z++)
                for(int y=r.y0;y<=r.y1;y++) {
                    int start=(z*ny+y)*nx;
                    for(int x=r.x0;x<=r.x1;x++)fn(start+x);
                }
        };
        for(auto &r:ranges)visit(r,[&](int k){++offsets[k+1];});
        offsets[0]=uint32_t(count+1);
        for(size_t k=1;k<=count;++k) {
            peak=std::max(peak,offsets[k]);
            offsets[k]+=offsets[k-1];
        }
        auto cursor=offsets;
        offsets.resize(words);
        for(auto &r:ranges)visit(r,[&](int k){offsets[cursor[k]++]=r.id;});
        return true;
    }
};
}

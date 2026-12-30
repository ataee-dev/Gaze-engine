#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include <stdexcept>
namespace gaze {
// World-space projector. normal points out of the receiving surface. The
// texture U axis points along right and V along cross(normal,right).
struct Decal {
    glm::vec3 center{0},right{1,0,0},normal{0,1,0},size{1,1,.05f};
    glm::vec3 tint{1};
    float opacity=1,roughness=.65f,metallic=0,normalScale=1;
    float minCosine=.52f,edge=.035f;
    int image=-1,surface=-1,source=-1;
    bool multiply=false;
    void validate(size_t images) const {
        for(int i=0;i<3;i++)
            if(!(std::isfinite(center[i]) && std::isfinite(size[i]) && size[i]>=.0001f &&
                 tint[i]>=0 && tint[i]<=1))throw std::invalid_argument("Invalid decal extents or colour");
        float nl=glm::length(normal),rl=glm::length(right);
        if(!(nl>1.e-6f && rl>1.e-6f && std::isfinite(nl) && std::isfinite(rl) &&
             std::abs(glm::dot(normal/nl,right/rl))<.999f))
            throw std::invalid_argument("Degenerate decal projection");
        if(!(opacity>=0 && opacity<=1 && roughness>=0 && roughness<=1 &&
             metallic>=0 && metallic<=1 && normalScale>=0 && normalScale<=8 &&
             minCosine>=0 && minCosine<=.99f && edge>=0 && edge<=.5f))
            throw std::invalid_argument("Invalid decal material");
        if(image<0 || size_t(image)>=images || surface< -1 || (surface>=0 && size_t(surface)>=images) || source< -1)
            throw std::invalid_argument("Invalid decal resource");
    }
};
}

#pragma once
#include "Map.hpp"
#include <limits>
#include <span>

namespace gaze {
// A world-space acceleration structure shared by the diffuse baker and probes.
struct Triangle {
    glm::vec3 origin, u, v, normal, reflectance, emission;
};
struct RayHit {
    int face=-1;
    float distance=std::numeric_limits<float>::max();
    glm::vec2 uv{0};
};
class Transport {
    struct Node {
        glm::vec3 lo,hi;
        int first,count,left=-1,right=-1;
    };
    std::vector<int> order;
    std::vector<Node> nodes;
    std::vector<Triangle> triangles;
    int build(int begin,int end);
    bool intersect(int node,glm::vec3 point,glm::vec3 ray,glm::vec3 inverse,
                   RayHit &hit,bool any) const;
  public:
    explicit Transport(const Map &map);
    std::span<const Triangle> faces() const { return triangles; }
    RayHit trace(glm::vec3 origin,glm::vec3 direction,float limit=1.e20f,bool any=false) const;
    glm::vec3 direct(const Lighting &rig,glm::vec3 point,glm::vec3 normal,
                     unsigned samplesPerSide) const;
};
}

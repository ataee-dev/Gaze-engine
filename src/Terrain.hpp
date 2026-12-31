#pragma once
#include "Map.hpp"
#include <array>

namespace gaze {
struct GroundPoint {
    float height;
    glm::vec4 weights;
};
struct GroundLayer {
    int color=-1;  // sRGB albedo, optional linear height in alpha
    int normal=-1; // tangent-space OpenGL normal, roughness multiplier in alpha
    float metres=1,roughness=.8f;
};
struct GroundMesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    unsigned transitions=0;
};
class Terrain {
    glm::vec2 origin;
    unsigned cells;
    float spacing;
    std::vector<GroundPoint> grid;
    std::array<GroundLayer,4> surfaces;
    std::vector<uint32_t> anchors;
    glm::vec2 heightRange{};
    bool pinned(glm::uvec2 midpoint,float edge) const;
    friend Batch ground(std::shared_ptr<const Terrain>,int);
    size_t index(unsigned x,unsigned z) const {return size_t(z)*(cells+1)+x;}
    Vertex sample(unsigned x,unsigned z) const;
  public:
    // Row major samples, X increasing fastest. Origin is the minimum XZ
    // corner. The grid has (cells+1)^2 points. Heights are in metres.
    Terrain(glm::vec2 origin,unsigned cells,float spacing,std::vector<GroundPoint>,
            std::array<GroundLayer,4> layers,const std::vector<glm::vec2> &contacts={});
    const auto &layers() const {return surfaces;}
    // A zero range forces the finest level everywhere.
    GroundMesh mesh(glm::vec2 eye,float range) const;
    float elevation(glm::vec2 xz) const;
    unsigned resolution() const {return cells;}
};
Batch ground(std::shared_ptr<const Terrain> field,int source);
}

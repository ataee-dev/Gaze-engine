#pragma once
#include <glm/glm.hpp>
#include <vector>
struct Map;
namespace gaze {
struct Probe {
    glm::vec4 position{0}; // w = 0 inactive, 1 valid, 2 relocated
    glm::vec4 lobes[6]{}; // Lambertian radiance per unit diffuse reflectance and sky visibility
    static constexpr int side=8;
    float distance[6*side*side]{};
};
static_assert(sizeof(Probe)==1648);
struct ProbeField {
    glm::vec3 origin{0};
    float spacing=1;
    glm::ivec3 shape{0};
    std::vector<Probe> probes;
    // Supply current world transforms. A deterministic full refresh does not rely
    // on screen visibility, previous lighting or the camera.
    void update(const Map &map);
    size_t count() const;
};
}

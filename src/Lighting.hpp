#pragma once
#include <filesystem>
#include <glm/glm.hpp>
#include <vector>

namespace gaze {
// Local -Z in glTF is the axis along which the light emits. Horizontal
// photometric angle zero lies along +X and increases towards local +Y.
enum class LightType { Directional, Point, Spot, Rectangle };
struct Light {
    LightType type = LightType::Point;
    glm::vec3 position{0}, direction{0,0,-1}, right{1,0,0}, color{1};
    float intensity = 1; // lux, cd, cd, cd/m² respectively. Gain for absolute IES data.
    float range = 0, inner = 0, outer = .78539816f; // metres (0 means unbounded), radians
    glm::vec2 size{1}; // full emitting dimensions of a one-sided rectangle
    int profile = -1;
    float radius = 0; // optional soft core for legacy point emitters
    bool castsShadow=true; // enabled by the local shadow quality setting
};
struct Photometry {
    std::vector<float> vertical, horizontal, candela;
    static Photometry load(const std::filesystem::path &path);
    float sample(float polarDegrees, float azimuthDegrees) const;
    void validate() const;
};
struct Lighting {
    float sun = 1, ambient = 1;
    bool atmosphere = true, emissiveProxies = true;
    std::vector<Light> lights;
    std::vector<Photometry> profiles;
    void validate() const;
};
struct PackedLight {
    glm::vec4 positionRange, powerType, axisOuter, rightWidth, upHeight, params;
    explicit PackedLight(const Light &);
};
static_assert(sizeof(PackedLight)==96);
}

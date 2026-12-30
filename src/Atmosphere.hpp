#pragma once
#include <glm/glm.hpp>
#include <span>
#include <cmath>
inline glm::vec3 sunAt(float hour) {
    float a = (hour - 6.f) * glm::radians(15.f);
    return glm::normalize(glm::vec3(.53f * std::cos(a), .87f * std::sin(a), -.84f * std::cos(a) + .14f));
}
struct SkyKey {
    float hour = 16.5f, rain = 0, snow = 0, fog = 0, wet = 0, cover = 0;
    bool operator==(const SkyKey &) const = default;
};
// Snapshot passed by value. Buffer views live until the end of draw().
struct Atmosphere {
    glm::vec3 sun{0, 1, 0}, car{}, heading{0, 0, -1};
    float rain = 0, snow = 0, mist = 0, wet = 0, cover = 0, speed = 0, slip = 0, brake = 0;
    float distance = 0, length = 1;
    std::span<const float> waves, tracks;
    std::span<const glm::vec4> particles;
    // Point locations and radiance scale for transient warm lights.
    std::span<const glm::vec4> flashes;
    static constexpr int grid = 128, bins = 2048;
};

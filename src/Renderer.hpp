#pragma once
#include "Map.hpp"
#include "Atmosphere.hpp"
#include <memory>
struct Grade {
    bool operator==(const Grade &) const = default;
    float exposure = 0, saturation = 1, warmth = 0, bloom = 1, focus = 20, blur = 0, bars = 0, fade = 0;
};
struct Placement {
    int source;
    bool single;
    glm::mat4 world;
    glm::vec4 color;
    bool operator==(const Placement &) const = default;
};
struct Camera {
    bool operator==(const Camera &) const = default;
    glm::vec3 eye, target;
    float fov;
    Grade grade{};
    SkyKey sky{};
};
struct Settings {
    bool balanced = false, cull = true;
};
struct Stats {
    size_t draws = 0, instances = 0, submitted = 0, triangles = 0;
};
class Renderer {
  public:
    virtual ~Renderer() = default;
    virtual void atmosphere(const Atmosphere &state) = 0;
    virtual Stats draw(const Camera &, int width, int height, float seconds) = 0;
    virtual void save(const std::filesystem::path &) = 0;
    virtual void sync(const std::vector<Placement> &) = 0;
    virtual uintptr_t preview() const = 0;
    virtual void present() = 0;
};
std::unique_ptr<Renderer> createOpenGL(const Map &, Settings);

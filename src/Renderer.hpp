#pragma once
#include "Map.hpp"
#include <memory>
struct Camera {
    glm::vec3 eye, target;
    float fov;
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
    virtual Stats draw(const Camera &, int width, int height, float seconds) = 0;
    virtual void save(const std::filesystem::path &) = 0;
    virtual void present() = 0;
};
std::unique_ptr<Renderer> createOpenGL(const Map &, Settings);

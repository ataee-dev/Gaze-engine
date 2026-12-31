#pragma once
#include "Scene.hpp"
struct GLFWwindow;
namespace gaze {
struct Export {
    fs::path directory;
    int w = 1280, h = 720, fps = 24, number = 0, total = 0;
    float start = 0, rate = 1;
    bool running = false;
    void begin(const Project &, Runtime &, const fs::path &, int, int, int, float, float, float speed = 1);
    void step(const Project &, Runtime &, Renderer &, const Map &);
};
int edit(GLFWwindow *, std::unique_ptr<Renderer> &, Map &, Settings, Project &, Runtime &, const fs::path &, const fs::path &, int,
         int, const fs::path &, int, float);
} // namespace gaze

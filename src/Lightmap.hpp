#pragma once
#include <cstdint>
#include <filesystem>
#include <glm/glm.hpp>
#include <vector>
struct Map;
namespace gaze {
struct BakeSettings {
    uint32_t resolution=32, rays=128, bounces=3, areaGrid=6;
};
struct Irradiance {
    glm::vec4 direct{0}, indirect{0};
    bool operator==(const Irradiance &) const = default;
};
struct Lightmap {
    uint32_t size=0;
    uint64_t signature=0;
    std::vector<Irradiance> pixels;
    void save(const std::filesystem::path &path) const;
    static Lightmap read(const std::filesystem::path &path,const Map &map);
};
Lightmap bake(const Map &map,BakeSettings settings);
void install(Map &map,Lightmap data);
}

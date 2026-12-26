#pragma once
#include <cstdint>
#include <filesystem>
#include <glm/glm.hpp>
#include <string>
#include <vector>
struct Image {
    std::vector<unsigned char> bytes;
};
struct Vertex {
    glm::vec3 p, n;
    glm::vec2 uv;
    glm::vec4 tangent{0}, color{1};
};
struct Material {
    int color = -1, normal = -1, mr = -1, occlusion = -1, emission = -1;
    float roughness = 1, metallic = 0, normalScale = 1, strength = 1;
    float alpha = 1, cutoff = -1, coat = 0, coatRoughness = 0;
    glm::vec3 emissive{0}, dielectric{.04f};
};
struct Batch : Material {
    int source = 0;
    std::string meshName;
    std::string name;
    glm::vec3 tint{1}, center{};
    float radius = 0;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<glm::mat4> transforms;
};
struct Map {
    std::vector<Image> images;
    std::vector<Batch> batches;
    explicit Map(const std::filesystem::path &);
};

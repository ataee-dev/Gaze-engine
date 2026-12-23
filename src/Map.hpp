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
};
struct Batch {
    int source = 0;
    std::string meshName;
    std::string name;
    int color = -1, normal = -1;
    float roughness = 1;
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

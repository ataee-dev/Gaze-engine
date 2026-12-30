#pragma once
#include "Lighting.hpp"
#include "Foliage.hpp"
#include "Decal.hpp"
#include "FogVolume.hpp"
#include "TextureView.hpp"
#include "ReflectionBox.hpp"
#include "Lightmap.hpp"
#include <cstdint>
#include <memory>
namespace gaze { class Animation; class Terrain; struct TileArchive; struct ClusterArchive; }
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
    glm::vec3 lightUV{0};
    glm::vec2 uv1{0};
};
// Explicit response classes for authored scene effects. Display names never
// select a shader. Numeric values are shared with the legacy GLSL material ABI.
enum class Response {
    Standard, Water, Foliage, Alpine, Curtain, Shore, Road, Bark, Bank, Grass,
    Steel, Carbon, Enamel, Amber, Glass, Paint, Brake, Lamp, Rubber, Chrome,
    Rock, Meadow, Brush, MedianNear, MedianFar
};
enum class HeightMode { Flat, Normal, Parallax, Displaced };
struct Material {
    gaze::Foliage foliage{};
    int heightMap=-1;
    float heightScale=0; // object units from peak to trough, linear red channel
    HeightMode heightMode=HeightMode::Parallax;
    gaze::Views views{};
    gaze::AlphaMode alphaMode=gaze::AlphaMode::Opaque;
    gaze::Faces faces=gaze::Faces::Authored;
    bool unlit=false;
    int specularMap=-1, specularColorMap=-1;
    float ior=1.5f,transmission=0;
    int transmissionMap=-1,thicknessMap=-1;
    glm::vec3 specularFactor{1};
    Response response = Response::Standard;
    int color = -1, normal = -1, mr = -1, occlusion = -1, emission = -1;
    int coatWeightMap=-1, coatRoughMap=-1, coatNormalMap=-1;
    float coatNormalScale=1, flakeCoverage=0, flakeSize=.005f;
    float anisotropy=0, rotation=0, sheenRoughness=0;
    int directionMap=-1, sheenMap=-1, sheenRoughMap=-1;
    glm::vec3 sheen{0};
    // Thin translucent media. Distances are in metres, extinction in m^-1.
    float subsurface=0, diffusionRadius=0, thickness=0;
    glm::vec3 extinction{0};
    float roughness = 1, metallic = 0, normalScale = 1, strength = 1;
    float alpha = 1, cutoff = -1, coat = 0, coatRoughness = 0;
    glm::vec3 emissive{0}, dielectric{.04f};
};
struct IndexLevel {
    float error=0;
    std::vector<uint32_t> indices;
};
struct Batch : Material {
    std::shared_ptr<const gaze::Terrain> terrain;
    std::shared_ptr<const gaze::ClusterArchive> clusters;
    std::shared_ptr<const gaze::TileArchive> tiles;
    std::vector<IndexLevel> levels;
    int source = 0, materialId=-1;
    bool inReflectionCapture=true;
    std::string meshName;
    std::string name;
    glm::vec3 tint{1}, center{};
    float radius = 0;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<glm::mat4> transforms;
};
struct Map {
    Map() = default;
    bool procedural = false, outdoor = false;
    gaze::Lighting lighting;
    std::vector<gaze::FogVolume> fogVolumes;
    gaze::Lightmap lightmap;
    std::vector<gaze::ReflectionBox> reflections;
    std::vector<gaze::Decal> decals;
    std::vector<Image> images;
    std::vector<Batch> batches;
    std::shared_ptr<const gaze::Animation> animation;
    struct Track {
        size_t first;
        std::shared_ptr<const gaze::Animation> animation;
    };
    std::vector<Track> tracks;
    std::vector<std::filesystem::path> resources;
    explicit Map(const std::filesystem::path &, bool importClips=false);
};

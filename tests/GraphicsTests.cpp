#include "Cascades.hpp"
#include "Irradiance.hpp"
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <stdexcept>

static void check(bool valid, const char *what) {
    if (!valid)
        throw std::runtime_error(what);
}
int main(int argc, char **argv) try {
    if (argc == 3 && std::string(argv[1]) == "--map") {
        Map imported(argv[2]);
        check(!imported.images.empty() && imported.batches.front().color >= 0, "base texture");
        std::cout << imported.batches.size() << " primitives, " << imported.images.size() << " images\n";
        return 0;
    }
    Camera camera{{0, 2, 18}, {0, 2, 0}, 44};
    Cascades a, b;
    glm::vec3 sun = glm::normalize(glm::vec3(-.72, .39, -.56));
    a.fit(camera, 1.7778f, sun, 2048, 180);
    camera.eye.x += .0001f;
    camera.target.x += .0001f;
    b.fit(camera, 1.7778f, sun, 2048, 180);
    for (int i = 0; i < 4; i++) {
        check(a.ends[i] > (i ? a.ends[i - 1] : 0.f), "non-monotonic split");
        auto delta = glm::vec2(a.transforms[i][3] - b.transforms[i][3]) * 1024.f;
        check(glm::length(delta - glm::round(delta)) < .001f, "fractional shadow drift");
    }
    float white[] = {1, 1, 1};
    auto sh = projectSky(white, 1, 1);
    check(std::abs(sh[0].x - .16f) < .001f, "irradiance normalization");
    for (int i = 1; i < 9; i++)
        check(glm::length(sh[i]) < .001f, "sky symmetry");
    check(qualityIndex("cinematic") == 4 && levels[0].samples == 0, "quality");
    auto dir = std::filesystem::current_path();
    float vertices[] = {0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    std::ofstream(dir / "triangle.bin", std::ios::binary)
        .write(reinterpret_cast<const char *>(vertices), sizeof(vertices));
    std::ofstream(dir / "triangle.gltf")
        << R"({"asset":{"version":"2.0"},"buffers":[{"uri":"triangle.bin","byteLength":72}],
    "bufferViews":[{"buffer":0,"byteLength":72}],
    "accessors":[{"bufferView":0,"componentType":5126,"type":"VEC3","count":3},{"bufferView":0,"byteOffset":36,"componentType":5126,"type":"VEC3","count":3}],
    "materials":[{"name":"Asphalt","pbrMetallicRoughness":{"metallicFactor":0.76,"roughnessFactor":0.3},"alphaMode":"MASK","alphaCutoff":0.45,"emissiveFactor":[1,0,0],"extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":4}}}],
    "meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1},"material":0}]}],"nodes":[{"mesh":0}]})";
    Map m(dir / "triangle.gltf");
    check(!m.outdoor && m.lighting.lights.empty() && m.batches.front().response == Response::Standard,
          "Material names must not change shader routing");
    auto &mat = m.batches.front();
    check(mat.metallic == .76f && mat.roughness == .3f && mat.emissive.x == 4 && mat.cutoff == .45f,
          "material");
    check(mat.indices.size() == 3 && mat.indices[2] == 2, "implicit indices");
    std::cout << "Graphics tests passed\n";
    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}

#include "Map.hpp"
#include <algorithm>
#include <cgltf.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace fs = std::filesystem;
static fs::path resource(const fs::path &root, std::string uri) {
    cgltf_decode_uri(uri.data());
    uri.resize(std::strlen(uri.c_str()));
    auto relative = fs::path(std::u8string(uri.begin(), uri.end()));
    if (relative.has_root_path() || uri.find(':') != std::string::npos)
        throw std::runtime_error("Expected relative asset URI");
    auto path = fs::canonical(root / relative);
    auto local = path.lexically_relative(root);
    if (local.empty() || *local.begin() == "..")
        throw std::runtime_error("Asset escapes map folder");
    return path;
}
Map::Map(const std::filesystem::path &path) {
    cgltf_options opt{};
    cgltf_data *raw = nullptr;
    auto root = fs::canonical(path).parent_path();
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot open map");
    std::vector<char> source((std::istreambuf_iterator<char>(input)), {});
    if (cgltf_parse(&opt, source.data(), source.size(), &raw) != cgltf_result_success)
        throw std::runtime_error("Invalid glTF file");
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
    for (size_t i = 0; i < raw->buffers_count; ++i) {
        auto &buf = raw->buffers[i];
        if (!buf.uri || std::string_view(buf.uri).starts_with("data:"))
            continue;
        auto file = resource(root, buf.uri);
        if (fs::file_size(file) < buf.size)
            throw std::runtime_error("Short glTF buffer");
        buf.data = std::malloc(buf.size);
        buf.data_free_method = cgltf_data_free_method_memory_free;
        if (!buf.data || !std::ifstream(file, std::ios::binary).read(static_cast<char *>(buf.data), buf.size))
            throw std::runtime_error("Cannot load glTF buffer");
    }
    if (cgltf_load_buffers(&opt, raw, nullptr) != cgltf_result_success ||
        cgltf_validate(raw) != cgltf_result_success)
        throw std::runtime_error("Invalid glTF buffers");
    for (size_t i = 0; i < raw->images_count; ++i) {
        auto v = raw->images[i].buffer_view;
        if (!v) {
            if (!raw->images[i].uri)
                throw std::runtime_error("Missing image");
            std::string_view uri(raw->images[i].uri);
            if (uri.starts_with("data:")) {
                auto comma = uri.find(',');
                if (comma == uri.npos || !uri.substr(0, comma).ends_with(";base64"))
                    throw std::runtime_error("Expected a base64 image");
                auto payload = uri.substr(comma + 1);
                if (payload.empty() || payload.size() % 4)
                    throw std::runtime_error("Invalid base64 length");
                size_t len = payload.size() / 4 * 3 - (payload.ends_with("==")  ? 2
                                                       : payload.ends_with("=") ? 1
                                                                                : 0);
                void *decoded = nullptr;
                if (cgltf_load_buffer_base64(&opt, len, payload.data(), &decoded) != cgltf_result_success)
                    throw std::runtime_error("Invalid image data");
                std::unique_ptr<unsigned char, decltype(&std::free)> bytes(
                    static_cast<unsigned char *>(decoded), std::free);
                images.push_back({{bytes.get(), bytes.get() + len}});
                continue;
            }
            std::ifstream img(resource(root, raw->images[i].uri), std::ios::binary);
            if (!img)
                throw std::runtime_error("Missing image file");
            images.push_back({{std::istreambuf_iterator<char>(img), {}}});
            continue;
        }
        auto p = cgltf_buffer_view_data(v);
        images.push_back({{p, p + v->size}});
    }
    auto imageId = [&](cgltf_texture_view v) {
        if (v.texture && (v.texcoord != 0 || v.has_transform))
            throw std::runtime_error("Only untransformed UV0 is supported");
        return v.texture && v.texture->image ? int(v.texture->image - raw->images) : -1;
    };
    for (size_t mi = 0; mi < raw->meshes_count; mi++) {
        auto &mesh = raw->meshes[mi];
        std::vector<glm::mat4> transforms;
        for (size_t i = 0; i < raw->nodes_count; i++) {
            const auto &node = raw->nodes[i];
            if (node.mesh == &mesh)
                cgltf_node_transform_world(&node, glm::value_ptr(transforms.emplace_back(1.f)));
        }
        if (transforms.empty())
            continue;
        for (size_t j = 0; j < mesh.primitives_count; j++) {
            auto &pr = mesh.primitives[j];
            auto p = cgltf_find_accessor(&pr, cgltf_attribute_type_position, 0);
            auto n = cgltf_find_accessor(&pr, cgltf_attribute_type_normal, 0);
            auto t = cgltf_find_accessor(&pr, cgltf_attribute_type_texcoord, 0);
            auto tan = cgltf_find_accessor(&pr, cgltf_attribute_type_tangent, 0);
            auto color = cgltf_find_accessor(&pr, cgltf_attribute_type_color, 0);
            if (!p || !n || pr.type != cgltf_primitive_type_triangles)
                throw std::runtime_error("Expected triangles with positions and normals");
            auto &b = batches.emplace_back();
            b.transforms = transforms;
            b.source = int(mi);
            b.meshName = mesh.name ? mesh.name : "Mesh";
            b.name = "Surface";
            if (auto mat = pr.material) {
                if (mat->name)
                    b.name = mat->name;
                auto &m = mat->pbr_metallic_roughness;
                b.color = imageId(m.base_color_texture);
                b.normal = imageId(mat->normal_texture);
                b.normalScale = mat->normal_texture.scale;
                b.mr = imageId(m.metallic_roughness_texture);
                b.occlusion = imageId(mat->occlusion_texture);
                b.strength = mat->occlusion_texture.scale;
                b.emission = imageId(mat->emissive_texture);
                b.emissive = glm::make_vec3(mat->emissive_factor);
                if (mat->has_emissive_strength)
                    b.emissive *= mat->emissive_strength.emissive_strength;
                b.roughness = m.roughness_factor;
                b.metallic = m.metallic_factor;
                b.tint = glm::make_vec3(m.base_color_factor);
                b.alpha = m.base_color_factor[3];
                if (mat->alpha_mode == cgltf_alpha_mode_mask)
                    b.cutoff = mat->alpha_cutoff;
                float ior = mat->has_ior ? mat->ior.ior : 1.5f;
                float r = (ior - 1) / (ior + 1);
                b.dielectric = glm::vec3(r * r);
                if (mat->has_specular)
                    b.dielectric *=
                        glm::make_vec3(mat->specular.specular_color_factor) * mat->specular.specular_factor;
                if (mat->has_clearcoat) {
                    b.coat = mat->clearcoat.clearcoat_factor;
                    b.coatRoughness = mat->clearcoat.clearcoat_roughness_factor;
                }
                if (!t && std::max({b.color, b.normal, b.mr, b.occlusion, b.emission}) >= 0)
                    throw std::runtime_error("Textured material requires UV0");
            }
            b.vertices.resize(p->count);
            glm::vec3 lo(1e9), hi(-1e9);
            for (size_t k = 0; k < p->count; k++) {
                auto &v = b.vertices[k];
                if (!cgltf_accessor_read_float(p, k, &v.p.x, 3) ||
                    !cgltf_accessor_read_float(n, k, &v.n.x, 3) ||
                    (t && !cgltf_accessor_read_float(t, k, &v.uv.x, 2)) ||
                    (tan && !cgltf_accessor_read_float(tan, k, &v.tangent.x, 4)) ||
                    (color && !cgltf_accessor_read_float(color, k, &v.color.x, 4)))
                    throw std::runtime_error("Bad accessor");
                lo = glm::min(lo, v.p);
                hi = glm::max(hi, v.p);
            }
            b.radius = glm::distance(lo, hi) * .5f;
            b.center = (hi + lo) * .5f;
            b.indices.resize(pr.indices ? pr.indices->count : p->count);
            for (size_t k = 0; k < b.indices.size(); k++)
                b.indices[k] = uint32_t(pr.indices ? cgltf_accessor_read_index(pr.indices, k) : k);
        }
    }
    if (batches.empty())
        throw std::runtime_error("Empty map");
}

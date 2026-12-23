#include "Map.hpp"
#include <algorithm>
#include <cgltf.h>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <stdexcept>
Map::Map(const std::filesystem::path &path) {
    cgltf_options opt{};
    cgltf_data *raw = nullptr;
    auto file = path.string();
    if (cgltf_parse_file(&opt, file.c_str(), &raw) != cgltf_result_success)
        throw std::runtime_error("Cannot parse " + file);
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
    if (raw->file_type != cgltf_file_type_glb || raw->buffers_count != 1 || raw->buffers->uri ||
        cgltf_load_buffers(&opt, raw, file.c_str()) != cgltf_result_success ||
        cgltf_validate(raw) != cgltf_result_success)
        throw std::runtime_error("Invalid embedded GLB");
    for (size_t i = 0; i < raw->images_count; ++i) {
        auto v = raw->images[i].buffer_view;
        if (!v)
            throw std::runtime_error("Only embedded textures are supported");
        auto p = cgltf_buffer_view_data(v);
        images.push_back({{p, p + v->size}});
    }
    auto imageId = [&](cgltf_texture_view v) {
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
            if (!pr.material || !p || !n || !t || !pr.indices || pr.type != cgltf_primitive_type_triangles)
                throw std::runtime_error("Expected indexed triangles, normal, UV0 and material");
            auto &b = batches.emplace_back();
            b.transforms = transforms;
            b.source = int(mi);
            b.meshName = mesh.name ? mesh.name : "Mesh";
            b.name = pr.material->name ? pr.material->name : "Surface";
            auto &m = pr.material->pbr_metallic_roughness;
            b.color = imageId(m.base_color_texture);
            b.normal = imageId(pr.material->normal_texture);
            b.roughness = m.roughness_factor;
            b.tint = glm::make_vec3(m.base_color_factor);
            b.vertices.resize(p->count);
            glm::vec3 lo(1e9), hi(-1e9);
            for (size_t k = 0; k < p->count; k++) {
                auto &v = b.vertices[k];
                if (!cgltf_accessor_read_float(p, k, &v.p.x, 3) ||
                    !cgltf_accessor_read_float(n, k, &v.n.x, 3) ||
                    !cgltf_accessor_read_float(t, k, &v.uv.x, 2))
                    throw std::runtime_error("Bad accessor");
                lo = glm::min(lo, v.p);
                hi = glm::max(hi, v.p);
            }
            b.radius = glm::distance(lo, hi) * .5f;
            b.center = (hi + lo) * .5f;
            b.indices.resize(pr.indices->count);
            for (size_t k = 0; k < b.indices.size(); k++)
                b.indices[k] = uint32_t(cgltf_accessor_read_index(pr.indices, k));
        }
    }
    if (batches.empty())
        throw std::runtime_error("Empty map");
}

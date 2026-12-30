#include "Animation.hpp"
#include "Map.hpp"
#include "Height.hpp"
#include "MeshImport.hpp"
#include "GeometryLOD.hpp"
#include <algorithm>
#include <array>
#include <cgltf.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <nlohmann/json.hpp>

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
Map::Map(const std::filesystem::path &path,bool importClips) {
    cgltf_options opt{};
    cgltf_data *raw = nullptr;
    auto root = fs::canonical(path).parent_path();
    auto asset=[&](const std::string &uri) {
        auto file=resource(root,uri);
        resources.push_back(file.lexically_relative(root));
        return file;
    };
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
        auto file = asset(buf.uri);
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
            std::ifstream img(asset(raw->images[i].uri), std::ios::binary);
            if (!img)
                throw std::runtime_error("Missing image file");
            images.push_back({{std::istreambuf_iterator<char>(img), {}}});
            continue;
        }
        auto p = cgltf_buffer_view_data(v);
        images.push_back({{p, p + v->size}});
    }
    for(size_t i=0;i<raw->nodes_count;++i) {
        const auto &node=raw->nodes[i];
        if(!node.light) continue;
        const auto &src=*node.light;
        glm::mat4 world(1);
        cgltf_node_transform_world(&node,glm::value_ptr(world));
        gaze::Light l;
        switch(src.type) {
        case cgltf_light_type_point: l.type=gaze::LightType::Point; break;
        case cgltf_light_type_directional: l.type=gaze::LightType::Directional; break;
        case cgltf_light_type_spot: l.type=gaze::LightType::Spot; break;
        default: throw std::runtime_error("Invalid KHR_lights_punctual type");
        }
        l.color=glm::make_vec3(src.color);
        l.position=glm::vec3(world[3]);
        l.direction=-glm::vec3(world[2]);
        l.right=glm::vec3(world[0]);
        l.intensity=src.intensity;
        l.range=src.range;
        l.inner=src.spot_inner_cone_angle;
        l.outer=src.spot_outer_cone_angle;
        lighting.lights.push_back(l);
    }
    // A companion file assigns response classes to glTF material indices.
    // Generic glTF has no implied scene, regardless of material/mesh names.
    std::vector<Response> responses(raw->materials_count, Response::Standard);
    struct Tissue {
        gaze::Foliage plant;
        float scatter=0, thickness=0;
        glm::vec3 extinction{};
    };
    std::vector<Tissue> foliage(raw->materials_count);
    struct Relief { int image=-1; float scale=0; unsigned levels=0; HeightMode mode=HeightMode::Parallax; };
    std::vector<Relief> relief(raw->materials_count);
    std::vector<bool> capture(raw->meshes_count,true);
    auto companion = path;
    fs::path bakedFile;
    gaze::MeshImport geometry;
    int lodLevels=0;
    bool animate=false;
    std::vector<gaze::AnimationSource> bindings;
    companion += ".render.json";
    if (fs::exists(companion)) {
        resources.push_back(companion.filename());
        auto config = nlohmann::json::parse(std::ifstream(companion));
        outdoor = config.value("outdoor", false);
        if(config.contains("geometry")) {
            const auto &options=config.at("geometry");
            if(!options.is_object())throw std::runtime_error("Expected geometry options");
            geometry.creaseDegrees=options.value("creaseDegrees",0.f);
            geometry.uvUnits=options.value("uvUnits",0.f);
            animate=options.value("animation",false);
            lodLevels=options.value("lodLevels",0);
            if(lodLevels<0 || lodLevels>5)throw std::runtime_error("Expected zero to five LOD levels");
            geometry.tangents=options.value("tangents",false);
            geometry.optimize=options.value("optimize",false);
            if(!(geometry.creaseDegrees>=0 && geometry.creaseDegrees<=180 && geometry.uvUnits>=0 &&
                 std::isfinite(geometry.uvUnits)))throw std::runtime_error("Invalid geometry options");
        }
        if(config.contains("lightmap")) bakedFile=asset(config.at("lightmap"));
        if(config.contains("fogVolumes")) {
            const auto &list=config.at("fogVolumes");
            if(!list.is_array() || list.size()>12)throw std::runtime_error("Expected up to twelve fog volumes");
            for(const auto &item:list) {
                auto xyz=[&](const char *key) {
                    auto &v=item.at(key);
                    if(!v.is_array() || v.size()!=3)throw std::runtime_error("Expected three fog components");
                    return glm::make_vec3(v.get<std::array<float,3>>().data());
                };
                auto &volume=fogVolumes.emplace_back();
                volume.low=xyz("low");volume.high=xyz("high");
                if(item.contains("albedo"))volume.albedo=xyz("albedo");
                volume.density=item.value("density",volume.density);
                volume.fade=item.value("fade",volume.fade);
                volume.validate();
            }
        }
        if(config.contains("reflections")) {
            const auto &list=config.at("reflections");
            if(!list.is_array() || list.size()>8)throw std::runtime_error("Expected up to eight reflection boxes");
            for(const auto &item:list) {
                auto xyz=[&](const char *name) {
                    auto &v=item.at(name);
                    if(!v.is_array() || v.size()!=3)throw std::runtime_error("Expected reflection coordinate");
                    return glm::make_vec3(v.get<std::array<float,3>>().data());
                };
                auto &box=reflections.emplace_back();
                box.origin=xyz("origin");box.low=xyz("low");box.high=xyz("high");
                box.influenceLow=item.contains("influenceLow")?xyz("influenceLow"):box.low;
                box.influenceHigh=item.contains("influenceHigh")?xyz("influenceHigh"):box.high;
                box.fade=item.value("fade",.5f);
                box.validate();
            }
            if(config.contains("excludeFromReflections"))
                for(auto &i:config.at("excludeFromReflections"))capture.at(i.get<size_t>())=false;
        }
        if(config.contains("heights")) {
            auto &entries=config.at("heights");
            if(!entries.is_array())throw std::runtime_error("Expected heights array");
            for(const auto &item:entries) {
                auto &h=relief.at(item.at("material").get<size_t>());
                if(h.image>=0)throw std::runtime_error("Duplicate height material");
                h.scale=item.at("scale");
                h.levels=item.value("subdivisions",0u);
                auto mode=item.value("mode",std::string("parallax"));
                if(mode=="displaced")h.mode=HeightMode::Displaced;
                else if(mode=="normal")h.mode=HeightMode::Normal;
                else if(mode!="parallax")throw std::runtime_error("Invalid height mode");
                if(!std::isfinite(h.scale) || h.scale<=0 || h.levels>9)
                    throw std::runtime_error("Invalid height scale or subdivision count");
                std::ifstream in(asset(item.at("file")),std::ios::binary);
                if(!in)throw std::runtime_error("Cannot open height field");
                h.image=int(images.size());
                images.push_back({{std::istreambuf_iterator<char>(in),{}}});
            }
        }
        if(config.contains("lighting")) {
            const auto &env=config.at("lighting");
            lighting.sun=env.value("sun",1.f);
            lighting.ambient=env.value("ambient",1.f);
            lighting.atmosphere=env.value("atmosphere",true);
            lighting.emissiveProxies=env.value("emissiveProxies",false);
            if(env.contains("lights")) {
                if(!env.at("lights").is_array()) throw std::runtime_error("Expected light array");
                for(const auto &item:env.at("lights")) {
                    gaze::Light l;
                    auto type=item.at("type").get<std::string>();
                    if(type=="spot") l.type=gaze::LightType::Spot;
                    else if(type=="directional") l.type=gaze::LightType::Directional;
                    else if(type=="rect") l.type=gaze::LightType::Rectangle;
                    else if(type!="point") throw std::runtime_error("Unknown light type");
                    auto vector=[&](const char *key,glm::vec3 &v) {
                        if(item.contains(key)) v=glm::make_vec3(item.at(key).get<std::array<float,3>>().data());
                    };
                    vector("position",l.position);
                    vector("direction",l.direction);
                    vector("right",l.right);
                    vector("color",l.color);
                    l.intensity=item.at("intensity").get<float>();
                    l.inner=item.value("inner",l.inner);
                    l.outer=item.value("outer",l.outer);
                    l.range=item.value("range",0.f);
                    l.radius=item.value("radius",0.f);
                    l.castsShadow=item.value("castsShadow",true);
                    if(item.contains("size"))
                        l.size=glm::make_vec2(item.at("size").get<std::array<float,2>>().data());
                    if(item.contains("ies")) {
                        l.profile=int(lighting.profiles.size());
                        lighting.profiles.push_back(gaze::Photometry::load(asset(item.at("ies"))));
                    }
                    lighting.lights.push_back(l);
                }
            }
        }
        if(config.contains("decals")) {
            const auto &list=config.at("decals");
            if(!list.is_array() || list.size()>64)throw std::runtime_error("Expected at most 64 decals");
            for(const auto &item:list) {
                auto xyz=[&](const char *key) {
                    const auto &v=item.at(key);
                    if(!v.is_array() || v.size()!=3)throw std::runtime_error("Expected decal triple");
                    return glm::make_vec3(v.get<std::array<float,3>>().data());
                };
                auto index=[&](const char *key) {
                    auto &v=item.at(key);
                    if(!v.is_number_unsigned() || v.get<uint64_t>()>INT32_MAX)
                        throw std::runtime_error("Invalid decal index");
                    return v.get<int>();
                };
                auto &d=decals.emplace_back();
                d.center=xyz("center");d.size=xyz("size");
                d.image=index("image");
                if(item.contains("surface"))d.surface=index("surface");
                if(item.contains("source")) {
                    d.source=index("source");
                    if(size_t(d.source)>=raw->meshes_count)throw std::runtime_error("Unknown decal receiver");
                }
                if(item.contains("right"))d.right=xyz("right");
                if(item.contains("normal"))d.normal=xyz("normal");
                if(item.contains("tint"))d.tint=xyz("tint");
                d.opacity=item.value("opacity",d.opacity);
                d.normalScale=item.value("normalScale",d.normalScale);
                d.metallic=item.value("metallic",d.metallic);
                d.roughness=item.value("roughness",d.roughness);
                d.edge=item.value("edge",d.edge);
                d.minCosine=item.value("minCosine",d.minCosine);
                d.multiply=item.value("multiply",d.multiply);
                d.validate(images.size());
            }
        }
        if(config.contains("foliage")) {
            auto &items=config.at("foliage");
            if(!items.is_array())throw std::runtime_error("Expected foliage array");
            for(const auto &item:items) {
                if(!item.at("material").is_number_unsigned())throw std::runtime_error("Expected material index");
                auto index=item.at("material").get<uint64_t>();
                if(index>=foliage.size())throw std::runtime_error("Unknown vegetation material");
                auto &f=foliage[index];
                if(f.plant.height>0)throw std::runtime_error("Repeated vegetation material");
                f.plant={item.at("height").get<float>(),item.value("bend",.025f)};
                f.plant.validate();
                f.scatter=item.value("scatter",0.f);
                f.thickness=item.value("thickness",0.f);
                if(item.contains("extinction")) {
                    auto &v=item.at("extinction");
                    if(!v.is_array() || v.size()!=3)throw std::runtime_error("Expected three absorption coefficients");
                    f.extinction=glm::make_vec3(v.get<std::array<float,3>>().data());
                }
                if(!(f.plant.height>0 && f.scatter>=0 && f.scatter<=1 && f.thickness>=0 &&
                     std::isfinite(f.thickness) && (!f.scatter || f.thickness>0)))
                    throw std::runtime_error("Invalid leaf thickness or scatter");
                for(int i=0;i<3;i++)if(!(f.extinction[i]>=0 && std::isfinite(f.extinction[i])))
                    throw std::runtime_error("Invalid leaf absorption");
            }
        }
        if(config.contains("responses")) {
            const auto &entries = config.at("responses");
            if (!entries.is_array() || entries.size() != responses.size())
                throw std::runtime_error("Render profile does not match glTF material count");
            for (size_t i=0; i<entries.size(); ++i) {
                if (!entries[i].is_number_unsigned() || entries[i] > int(Response::MedianFar))
                    throw std::runtime_error("Unknown material response");
                responses[i] = Response(entries[i].get<int>());
            }
        }
    }
    lighting.validate();
    animate |= importClips && (raw->animations_count || raw->skins_count);
    if(animate && !bakedFile.empty())throw std::runtime_error("Animated geometry cannot use static lightmaps");
    for (size_t mi = 0; mi < raw->meshes_count; mi++) {
        auto &mesh = raw->meshes[mi];
        std::vector<glm::mat4> transforms;
        std::vector<size_t> nodes;
        for (size_t i = 0; i < raw->nodes_count; i++) {
            const auto &node = raw->nodes[i];
            if (node.mesh == &mesh) {
                nodes.push_back(i);
                cgltf_node_transform_world(&node, glm::value_ptr(transforms.emplace_back(1.f)));
            }
        }
        if (transforms.empty())
            continue;
        // Animation can assign different skin matrices and morph weights to
        // each node referencing a primitive. Static maps keep their instancing.
        for(size_t instance=0;instance<(animate?nodes.size():1);instance++)
        for (size_t j = 0; j < mesh.primitives_count; j++) {
            auto &pr = mesh.primitives[j];
            auto p = cgltf_find_accessor(&pr, cgltf_attribute_type_position, 0);
            auto n = cgltf_find_accessor(&pr, cgltf_attribute_type_normal, 0);
            auto t = cgltf_find_accessor(&pr, cgltf_attribute_type_texcoord, 0);
            auto t1 = cgltf_find_accessor(&pr, cgltf_attribute_type_texcoord, 1);
            auto tan = cgltf_find_accessor(&pr, cgltf_attribute_type_tangent, 0);
            auto color = cgltf_find_accessor(&pr, cgltf_attribute_type_color, 0);
            if (!p || pr.type != cgltf_primitive_type_triangles)
                throw std::runtime_error("Expected triangles with positions");
            auto &b = batches.emplace_back();
            if(animate)b.transforms.push_back(transforms[instance]);
            else b.transforms=transforms;
            bool deform=animate && (raw->nodes[nodes[instance]].skin || pr.targets_count);
            std::vector<uint32_t> remap;
            b.source = int(mi);
            b.inReflectionCapture=capture[mi];
            b.meshName = mesh.name ? mesh.name : "Mesh";
            b.name = "Surface";
            using gaze::Slot;
            auto imageId = [&](Slot slot,const cgltf_texture_view &view) {
                if(!view.texture)return -1;
                if(!view.texture->image)throw std::runtime_error("Missing texture source");
                auto &binding=b.views.at(size_t(slot));
                binding.channel=view.texcoord;
                if(view.has_transform) {
                    const auto &tr=view.transform;
                    if(tr.has_texcoord)binding.channel=tr.texcoord;
                    binding.offset=glm::make_vec2(tr.offset);
                    binding.scale=glm::make_vec2(tr.scale);
                    binding.rotation=tr.rotation;
                }
                if((binding.channel!=0 && binding.channel!=1) || !(binding.channel?bool(t1):bool(t) || geometry.uvUnits>0))
                    throw std::runtime_error("Expected selected TEXCOORD_0 or TEXCOORD_1");
                if(const auto *sampler=view.texture->sampler) {
                    auto &s=binding.sampler;
                    if(sampler->min_filter)s.minFilter=sampler->min_filter;
                    if(sampler->mag_filter)s.magFilter=sampler->mag_filter;
                    s.wrapS=sampler->wrap_s;
                    s.wrapT=sampler->wrap_t;
                }
                return int(view.texture->image-raw->images);
            };
            b.faces=gaze::Faces::Front;
            b.metallic=1; // glTF default for an omitted material
            if (auto mat = pr.material) {
                b.materialId=int(mat-raw->materials);
                b.faces=mat->double_sided?gaze::Faces::Both:gaze::Faces::Front;
                b.unlit=mat->unlit;
                b.alphaMode=mat->alpha_mode==cgltf_alpha_mode_blend?gaze::AlphaMode::Blend:
                            mat->alpha_mode==cgltf_alpha_mode_mask?gaze::AlphaMode::Mask:gaze::AlphaMode::Opaque;
                b.response = responses.at(mat - raw->materials);
                if (mat->name)
                    b.name = mat->name;
                auto &m = mat->pbr_metallic_roughness;
                b.color = imageId(Slot::Base, m.base_color_texture);
                b.normal = imageId(Slot::Normal, mat->normal_texture);
                b.normalScale = mat->normal_texture.scale;
                b.mr = imageId(Slot::MR, m.metallic_roughness_texture);
                b.occlusion = imageId(Slot::AO, mat->occlusion_texture);
                b.strength = mat->occlusion_texture.scale;
                b.emission = imageId(Slot::Emission, mat->emissive_texture);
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
                if(!std::isfinite(ior) || (ior<1 && ior!=0))
                    throw std::runtime_error("Invalid KHR_materials_ior");
                if(mat->has_anisotropy) {
                    b.anisotropy=mat->anisotropy.anisotropy_strength;
                    b.rotation=mat->anisotropy.anisotropy_rotation;
                    b.directionMap=imageId(Slot::Direction, mat->anisotropy.anisotropy_texture);
                }
                if(mat->has_sheen) {
                    b.sheen=glm::make_vec3(mat->sheen.sheen_color_factor);
                    b.sheenRoughness=mat->sheen.sheen_roughness_factor;
                    b.sheenMap=imageId(Slot::Sheen, mat->sheen.sheen_color_texture);
                    b.sheenRoughMap=imageId(Slot::SheenRough, mat->sheen.sheen_roughness_texture);
                }
                b.ior=ior;
                if(mat->has_transmission) {
                    auto &volume=mat->transmission;
                    b.transmission=volume.transmission_factor;
                    if(!(b.transmission>=0 && b.transmission<=1))
                        throw std::runtime_error("Invalid KHR_materials_transmission");
                    b.transmissionMap=imageId(Slot::Transmission,volume.transmission_texture);
                }
                if(mat->has_volume) {
                    auto &v=mat->volume;
                    b.thickness=v.thickness_factor;
                    b.thicknessMap=imageId(Slot::Thickness,v.thickness_texture);
                    if(!(b.thickness>=0 && std::isfinite(b.thickness) && v.attenuation_distance>0))
                        throw std::runtime_error("Invalid KHR_materials_volume dimensions");
                    for(int i=0;i<3;i++) {
                        float a=v.attenuation_color[i];
                        if(!(a>=0 && a<=1))throw std::runtime_error("Invalid attenuation color");
                        b.extinction[i]=-std::log(std::max(a,1.e-30f))/v.attenuation_distance;
                        if(!std::isfinite(b.extinction[i]))throw std::runtime_error("Invalid extinction");
                    }
                }
                float r = (ior - 1) / (ior + 1);
                b.dielectric = glm::vec3(r * r);
                if (mat->has_specular) {
                    b.specularMap=imageId(Slot::Specular,mat->specular.specular_texture);
                    b.specularColorMap=imageId(Slot::SpecularColor,mat->specular.specular_color_texture);
                    b.specularFactor=glm::make_vec3(mat->specular.specular_color_factor)*mat->specular.specular_factor;
                    b.dielectric*=b.specularFactor;
                }
                if (mat->has_clearcoat) {
                    b.coatWeightMap=imageId(Slot::Coat, mat->clearcoat.clearcoat_texture);
                    b.coatRoughMap=imageId(Slot::CoatRough, mat->clearcoat.clearcoat_roughness_texture);
                    b.coatNormalMap=imageId(Slot::CoatNormal, mat->clearcoat.clearcoat_normal_texture);
                    b.coatNormalScale=mat->clearcoat.clearcoat_normal_texture.scale;
                    b.coat = mat->clearcoat.clearcoat_factor;
                    b.coatRoughness = mat->clearcoat.clearcoat_roughness_factor;
                }
                const auto &f=foliage[b.materialId];
                b.foliage=f.plant;
                if(f.scatter>0) {
                    if(b.transmission>0 || b.unlit || b.alphaMode==gaze::AlphaMode::Blend)
                        throw std::runtime_error("Use lit opaque or masked leaf tissue");
                    b.faces=gaze::Faces::Both;
                    b.subsurface=f.scatter;
                    b.thickness=f.thickness;
                    b.extinction=f.extinction;
                }
            }
            b.vertices.resize(p->count);
            glm::vec3 lo(1e9), hi(-1e9);
            for (size_t k = 0; k < p->count; k++) {
                auto &v = b.vertices[k];
                if (!cgltf_accessor_read_float(p, k, &v.p.x, 3) ||
                    (n && !cgltf_accessor_read_float(n, k, &v.n.x, 3)) ||
                    (t1 && !cgltf_accessor_read_float(t1,k,&v.uv1.x,2)) ||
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
            if(b.indices.size()%3)throw std::runtime_error("Incomplete triangle");
            if(geometry.enabled()) {
                remap=gaze::prepareMesh(b,geometry,n!=nullptr,t!=nullptr,tan!=nullptr);
            } else if(!n) {
                // glTF specifies flat normals when NORMAL is missing. Split
                // shared corners to prevent accidental smoothing across faces.
                if(deform)remap=b.indices;
                auto vertices=std::move(b.vertices);
                b.vertices.resize(b.indices.size());
                for(size_t k=0;k<b.indices.size();k+=3) {
                    auto *face=&b.vertices[k];
                    for(size_t q=0;q<3;++q) {
                        face[q]=vertices.at(b.indices[k+q]);
                        b.indices[k+q]=uint32_t(k+q);
                    }
                    auto axis=glm::cross(face[1].p-face[0].p,face[2].p-face[0].p);
                    auto normal=glm::length(axis)>0?glm::normalize(axis):glm::vec3(0,0,1);
                    for(int q=0;q<3;++q){face[q].n=normal;face[q].tangent=glm::vec4(0);}
                }
            }
            if(b.materialId>=0 && relief[b.materialId].image>=0) {
                if(!t && geometry.uvUnits<=0)throw std::runtime_error("Height field requires UV0");
                const auto &h=relief[b.materialId];
                b.heightMap=h.image;b.heightScale=h.scale;b.heightMode=h.mode;
                if(deform && h.levels)throw std::runtime_error("Deformation does not support subdivision");
                gaze::subdivide(b,h.levels);
            }
            if(animate)bindings.push_back({nodes[instance],j,std::move(remap)});
            if(lodLevels && !deform && bakedFile.empty())gaze::generateLevels(b,unsigned(lodLevels));
        }
    }
    if (batches.empty())
        throw std::runtime_error("Empty map");
    if(animate)animation=std::make_shared<gaze::Animation>(*raw,*this,bindings);
    if(!bakedFile.empty()) gaze::install(*this,gaze::Lightmap::read(bakedFile,*this));
}

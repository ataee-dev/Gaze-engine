#include "Environment.hpp"
#include "Renderer.hpp"
#include "Cascades.hpp"
#include "Irradiance.hpp"
#include "Profiler.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <stb_image.h>
#include <stb_image_write.h>
#include <stdexcept>
using namespace glm;
namespace {
void require(bool ok, std::string msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
GLuint texture(int w, int h, GLenum format, bool mip = false) {
    GLuint id;
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    glTextureStorage2D(id, mip ? 1 + int(std::log2(std::max(w, h))) : 1, format, w, h);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (!mip) {
        glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else if (GLAD_GL_EXT_texture_filter_anisotropic)
        glTextureParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, 4);
    return id;
}
struct Target {
    int w = 0, h = 0;
    GLuint motion=0, indirect=0;
    GLuint fbo = 0, color = 0, depth = 0, geometry = 0;
    void release() {
        glDeleteTextures(1,&motion);
        glDeleteTextures(1,&indirect);
        motion=indirect=0;
        glDeleteTextures(1, &geometry);
        glDeleteTextures(1, &color);
        glDeleteTextures(1, &depth);
        glDeleteFramebuffers(1, &fbo);
        geometry = color = depth = fbo = 0;
        w = h = 0;
    }
    ~Target() { release(); }
    void resize(int width, int height, GLenum format, bool z = true, bool mrt = false) {
        if (w == width && h == height && mrt == (geometry != 0))
            return;
        release();
        w = width;
        h = height;
        glCreateFramebuffers(1, &fbo);
        if (format) {
            color = texture(w, h, format);
            glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, color, 0);
        } else {
            glNamedFramebufferDrawBuffer(fbo, GL_NONE);
            glNamedFramebufferReadBuffer(fbo, GL_NONE);
        }
        if (mrt) {
            geometry = texture(w, h, GL_RGBA16F);
            glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT1, geometry, 0);
            motion=texture(w,h,GL_RGBA16F);
            indirect=texture(w,h,GL_R11F_G11F_B10F);
            glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT2,motion,0);
            glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT3,indirect,0);
            GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2,GL_COLOR_ATTACHMENT3};
            glNamedFramebufferDrawBuffers(fbo, 4, buffers);
        }
        if (z) {
            depth = texture(w, h, GL_DEPTH_COMPONENT24);
            glNamedFramebufferTexture(fbo, GL_DEPTH_ATTACHMENT, depth, 0);
        }
        require(glCheckNamedFramebufferStatus(fbo, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE,
                "Incomplete framebuffer");
    }
    void bind() {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
};
struct Instance {
    mat4 model;
    vec4 color;
    mat4 prior;
};
struct Mesh {
    int source;
    vec3 center;
    float radius;
    std::vector<mat4> original;
    void append(mat4 m, vec4 color) {
        float s = std::max({length(vec3(m[0])), length(vec3(m[1])), length(vec3(m[2]))});
        bounds.emplace_back(vec3(m * vec4(center, 1)), radius * s);
        transforms.push_back({m, color,m});
    }
    GLuint vao = 0, vbo = 0, ibo = 0, instances = 0, col = 0, nrm = 0;
    int count = 0, kind = 0;
    vec3 tint;
    Material mat;
    GLuint mr = 0, occ = 0, em = 0;
    std::vector<Instance> transforms;
    std::vector<vec4> bounds;
    void init(const Batch &b, const std::vector<GLuint> &ids) {
        tint = b.tint;
        mat = b;
        mr = b.mr < 0 ? 0 : ids.at(2 * b.mr);
        occ = b.occlusion < 0 ? 0 : ids.at(2 * b.occlusion);
        em = b.emission < 0 ? 0 : ids.at(2 * b.emission + 1);
        kind = b.name == "Water"           ? 1
               : b.name.starts_with("Fir") ? 2
               : b.name == "Alpine"        ? 3
               : b.name == "Light"         ? 4
               : b.name == "Shore"         ? 5
                                           : 0;
        const char *types[] = {"Asphalt", "Bark",      "Bank", "Sward", "Steel",  "Carbon", "Enamel", "Amber",
                               "Glass",   "Vermilion", "Ruby", "Lamp",  "Rubber", "Chrome", "Granite"};
        for (int i = 0; i < 15; i++)
            if (b.name == types[i])
                kind = 6 + i;
        col = b.color >= 0 ? ids.at(2 * b.color + 1) : 0;
        nrm = b.normal >= 0 ? ids.at(2 * b.normal) : 0;
        count = int(b.indices.size());
        original = b.transforms;
        source = b.source;
        center = b.center;
        radius = b.radius;
        for (const auto &m : original)
            append(m, {1, 1, 1, 0});
        glCreateVertexArrays(1, &vao);
        glCreateBuffers(1, &vbo);
        glCreateBuffers(1, &ibo);
        glCreateBuffers(1, &instances);
        glNamedBufferStorage(vbo, b.vertices.size() * sizeof(Vertex), b.vertices.data(), 0);
        glNamedBufferStorage(ibo, b.indices.size() * 4, b.indices.data(), 0);
        glVertexArrayElementBuffer(vao, ibo);
        glVertexArrayVertexBuffer(vao, 0, vbo, 0, sizeof(Vertex));
        glVertexArrayVertexBuffer(vao, 1, instances, 0, sizeof(Instance));
        glVertexArrayBindingDivisor(vao, 1, 1);
        for(int i=0;i<4;i++){
            glEnableVertexArrayAttrib(vao,10+i);
            glVertexArrayAttribFormat(vao,10+i,4,GL_FLOAT,GL_FALSE,offsetof(Instance,prior)+i*sizeof(vec4));
            glVertexArrayAttribBinding(vao,10+i,1);
        }
        for (int i = 8; i <= 9; ++i) {
            glEnableVertexArrayAttrib(vao, i);
            glVertexArrayAttribFormat(vao, i, 4, GL_FLOAT, GL_FALSE,
                                      i == 8 ? offsetof(Vertex, tangent) : offsetof(Vertex, color));
            glVertexArrayAttribBinding(vao, i, 0);
        }
        for (int i = 0; i < 8; i++) {
            GLuint offset = i == 0   ? offsetof(Vertex, p)
                            : i == 1 ? offsetof(Vertex, n)
                            : i == 2 ? offsetof(Vertex, uv)
                                     : (i - 3) * sizeof(vec4);
            glEnableVertexArrayAttrib(vao, i);
            glVertexArrayAttribFormat(vao, i, i < 2 ? 3 : i == 2 ? 2 : 4, GL_FLOAT, GL_FALSE, offset);
            glVertexArrayAttribBinding(vao, i, i >= 3 ? 1 : 0);
        }
    }
    ~Mesh() {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ibo);
        glDeleteBuffers(1, &instances);
    }
};
struct Frustum {
    vec4 planes[6];
    explicit Frustum(mat4 vp) {
        auto t = transpose(vp);
        for (int i = 0; i < 6; i++) {
            auto p = t[3] + (i % 2 ? 1.f : -1.f) * t[i / 2];
            planes[i] = p / length(vec3(p));
        }
    }
    bool contains(vec4 b) const {
        for (auto p : planes)
            if (dot(p, vec4(vec3(b), 1)) < -b.w)
                return false;
        return true;
    }
};
class GLRenderer final : public Renderer {
    Settings opt;
    std::vector<GLuint> ids;
    std::vector<Mesh> meshes;
    std::vector<Instance> visible;
    std::vector<Placement> previous;
    bool synced = false;
    GpuTimer timer;
    Target shadow, mirror, roadMirror, scene, final, opaque;
    bool refractWater = false;
    std::vector<vec3> lights;
    GLuint surface = 0, sky = 0, post = 0, depth = 0, empty = 0, env = 0;
    mat4 lightVP;
    Cascades splits;
    std::array<Target, 4> cascadeMaps;
    int cascadeSize = 0;
    bool lodge = false;
    void localLights() {
        std::vector<vec4> points, radiance;
        auto add = [&](vec3 p, vec3 rgb, float radius) {
            if (points.size() >= 16)
                return;
            points.emplace_back(p, radius);
            radiance.emplace_back(rgb, 0);
        };
        if (lodge) {
            auto transform = translate(mat4(1), vec3(6, 0, -10)) * rotate(mat4(1), -.55f, vec3(0, 1, 0));
            auto lamp = [&](vec3 p, float power) {
                add(vec3(transform * vec4(p, 1)), vec3(1, .345, .065) * power, .28f);
            };
            for (float side : {-1.f, 1.f}) {
                lamp({side * 3.73f, 2.14f, 5.15f}, 3);
                lamp({side * 1.88f, 2.64f, 3.76f}, 2);
            }
            lamp({0, 3.75f, 3.9f}, 2.4f);
        }
        for (const auto &m : meshes) {
            if (m.kind == 4 || length(m.mat.emissive) < .001f)
                continue;
            for (const auto &b : m.bounds) {
                add(vec3(b), m.mat.emissive * std::min(5.f, b.w * b.w * 3.f), std::max(.08f, b.w * .42f));
                if (points.size() == 16)
                    break;
            }
        }
        glProgramUniform1i(surface, 65, int(points.size()));
        if (!points.empty()) {
            glProgramUniform4fv(surface, 66, int(points.size()), value_ptr(points.front()));
            glProgramUniform4fv(surface, 82, int(points.size()), value_ptr(radiance.front()));
        }
    }
    bool hasWater=false;
    bool outdoor = false, driving = false;
    GLuint wave = 0, tracks = 0, vfx = 0, particleBuffer = 0;
    Atmosphere atm;
    void environment(GLuint id, float time) {
        glProgramUniform4f(id, 17, atm.sun.x, atm.sun.y, atm.sun.z, time);
        glProgramUniform4f(id, 18, atm.rain, atm.snow, atm.mist, atm.wet);
        if (id == sky)
            return;
        glProgramUniform4f(id, 19, atm.car.x, atm.car.y, atm.car.z, atm.speed);
        glProgramUniform4f(id, 20, atm.heading.x, atm.heading.y, atm.heading.z, atm.brake);
        glProgramUniform4f(id, 21, atm.cover, atm.slip, atm.distance, atm.length);
        int n = std::min(6, int(lights.size()));
        glProgramUniform1i(id, 22, n);
        if (n)
            glProgramUniform3fv(id, 23, n, value_ptr(lights[0]));
    }
    void effects(const mat4 &vp, vec3 eye, float time) {
        int count = int(atm.particles.size() / 2);
        int rain = int(atm.rain * 9200), snow = int(atm.snow * 5500);
        if (!(count + rain + snow))
            return;
        glUseProgram(vfx);
        glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(vp));
        glUniform3fv(4, 1, value_ptr(eye));
        glUniform4f(5, time, atm.sun.y, atm.slip, atm.cover);
        glUniform2i(6, rain, snow);
        glUniform3fv(7, 1, value_ptr(atm.car));
        glNamedBufferData(particleBuffer, std::max<size_t>(32, atm.particles.size_bytes()),
                          count ? atm.particles.data() : nullptr, GL_STREAM_DRAW);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, particleBuffer);
        glBindVertexArray(empty);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, rain + snow + count);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    float turbidity = 1;
    GLuint vapor=0, temporal=0;
    Target history,current;
    bool validHistory=false;
    Camera lastCamera{};
    mat4 priorVP{1};
    float previousTime=0;
    int sampleIndex=0;
    static float halton(int n,int base){
        float v=0,f=1;
        while(n){f/=base;v+=f*(n%base);n/=base;}
        return v;
    }
    bool baked = false;
    mat4 lastVP{0};
    Stats render(Target &target, mat4 vp, vec3 eye, int pass, float time) {
        target.bind();
        Stats stats;
        glDisable(GL_CULL_FACE);
        if (pass != 2) {
            glDisable(GL_DEPTH_TEST);
            if (outdoor) {
                environment(sky, time);
                environment(surface, time);
                glBindTextureUnit(5, wave);
                glBindTextureUnit(6, tracks);
            }
            for(int idx=1;idx<4;++idx) glColorMaski(idx, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glBindTextureUnit(0,vapor);
            glUseProgram(sky);
            glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(inverse(vp)));
            glUniform3fv(4, 1, value_ptr(eye));
            glBindTextureUnit(2, env);
            glBindVertexArray(empty);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        for(int idx=1;idx<4;++idx) glColorMaski(idx, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glUseProgram(pass == 2 ? depth : surface);
        glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(vp));
        if (pass != 2) {
            glUniformMatrix4fv(4, 1, GL_FALSE, value_ptr(lightVP));
            glUniform3fv(8, 1, value_ptr(eye));
            glUniform1i(9, pass);
            glUniform1f(10, time);
            glUniformMatrix4fv(100,1,GL_FALSE,value_ptr(priorVP));
            glUniform1f(44, turbidity);
            glUniform1i(98, refractWater);
            glUniform2f(11, float(target.w), float(target.h));
            glUniform1i(64, cascadeSize);
            if (cascadeSize) {
                glUniformMatrix4fv(45, 4, GL_FALSE, value_ptr(splits.transforms[0]));
                glUniform4fv(61, 1, value_ptr(splits.ends));
                glUniform4fv(62, 1, value_ptr(splits.spans));
                glUniform4fv(63, 1, value_ptr(splits.viewDepth));
                for (int i = 0; i < 4; i++)
                    glBindTextureUnit(11 + i, cascadeMaps[i].depth);
            }
            glBindTextureUnit(3, shadow.depth);
            glBindTextureUnit(4, pass ? 0 : mirror.color);
            if (outdoor)
                glBindTextureUnit(7, pass ? 0 : roadMirror.color);
        }
        Frustum frustum(vp);
        // Water reads a snapshot of all opaque geometry. Never sample the active draw target.
        bool copied = false;
        for (int layer = 0; layer < (pass == 0 ? 2 : 1); ++layer)
            for (auto &m : meshes) {
                if ((m.kind == 1) != (layer == 1))
                    continue;
                if (layer == 1 && refractWater && !copied) {
                    opaque.resize(target.w, target.h, GL_RGBA16F);
                    glBlitNamedFramebuffer(target.fbo, opaque.fbo, 0, 0, target.w, target.h, 0, 0, target.w,
                                           target.h, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
                    glBindTextureUnit(7, opaque.color);
                    glBindTextureUnit(15, opaque.depth);
                    copied = true;
                }
                if ((pass != 0 && m.kind == 1) || (pass == 2 && m.kind == 3) || (pass == 3 && m.kind == 6))
                    continue;
                stats.submitted += m.transforms.size();
                visible.clear();
                for (size_t i = 0; i < m.transforms.size(); i++) {
                    if (opt.cull && !frustum.contains(m.bounds[i]))
                        continue;
                    if (outdoor && opt.cull && m.transforms.size() > 10) {
                        float cutoff = pass == 2      ? 140.f
                                       : m.kind == 7  ? 95.f
                                       : m.kind == 20 ? 155.f
                                       : m.kind == 2  ? 415.f
                                                      : 280.f;
                        auto diff = vec3(m.bounds[i]) - atm.car;
                        if (dot(diff, diff) > cutoff * cutoff)
                            continue;
                    }
                    visible.push_back(m.transforms[i]);
                }
                if (visible.empty())
                    continue;
                stats.draws++;
                stats.instances += visible.size();
                stats.triangles += m.count / 3 * visible.size();
                glNamedBufferData(m.instances, visible.size() * sizeof(Instance), visible.data(),
                                  GL_STREAM_DRAW);
                glBindTextureUnit(0, m.col);
                glBindTextureUnit(1, m.nrm);
                auto &a = m.mat;
                glUniform2f(29, a.alpha, a.cutoff);
                glUniform1i(15, m.col != 0);
                if (pass != 2) {
                    glUniform3fv(13, 1, value_ptr(m.tint));
                    glUniform1i(12, m.kind);
                    glUniform1f(14, a.roughness);
                    glBindTextureUnit(8, m.mr);
                    glBindTextureUnit(9, m.occ);
                    glBindTextureUnit(10, m.em);
                    glUniform4f(30, a.metallic, a.normalScale, a.strength, a.coat);
                    glUniform4f(31, a.emissive.x, a.emissive.y, a.emissive.z, 0);
                    glUniform4f(32, a.dielectric.x, a.dielectric.y, a.dielectric.z, a.coatRoughness);
                    glUniform3i(33, m.mr != 0, m.occ != 0, m.em != 0);
                    glUniform1i(16, m.nrm != 0);
                }
                glBindVertexArray(m.vao);
                glDrawElementsInstanced(GL_TRIANGLES, m.count, GL_UNSIGNED_INT, nullptr,
                                        GLsizei(visible.size()));
            }
        if (outdoor && pass == 0) {
            for(int idx=1;idx<4;++idx) glColorMaski(idx, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            effects(vp, eye, time);
            for(int idx=1;idx<4;++idx) glColorMaski(idx, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        }
        return stats;
    }

  public:
    GLRenderer(const Map &map, Settings s) : opt(s), meshes(map.batches.size()) {
        try {
            initialize(map);
        } catch (...) {
            destroy();
            throw;
        }
    }

  private:
    void initialize(const Map &map) {
        if (opt.quality < 0)
            opt.quality = opt.balanced ? 2 : 4;
        outdoor =
            std::any_of(map.batches.begin(), map.batches.end(), [](auto &b) { return b.name == "Asphalt"; });
        lodge = std::any_of(map.batches.begin(), map.batches.end(),
                            [](auto &b) { return b.meshName == "Fjord lodge"; });
        surface = program(outdoor ? "drive/scene.vert" : "scene.vert",
                          outdoor ? "drive/surface.frag" : "surface.frag");
        sky = program("quad.vert", outdoor ? "drive/sky.frag" : "sky.frag");
        const auto lut=gaze::brdfTable();
        glProgramUniform2fv(surface,120,144,value_ptr(lut.front()));
        temporal=program("quad.vert","temporal.frag");
        glCreateTextures(GL_TEXTURE_3D,1,&vapor);
        glTextureStorage3D(vapor,1,GL_R8,64,64,64);
        std::vector<unsigned char> noise(64*64*64);
        uint32_t seed=1234567;
        for(auto &b:noise){seed=1664525u*seed+1013904223u;b=seed>>24;}
        glTextureSubImage3D(vapor,0,0,0,0,64,64,64,GL_RED,GL_UNSIGNED_BYTE,noise.data());
        glTextureParameteri(vapor,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        if (outdoor) {
            vfx = program("drive/vfx.vert", "drive/vfx.frag");
            glCreateBuffers(1, &particleBuffer);
            wave = texture(Atmosphere::grid, Atmosphere::grid, GL_R16F);
            tracks = texture(Atmosphere::bins, 1, GL_RG16F);
            glTextureParameteri(wave, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTextureParameteri(wave, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glClearTexImage(wave, 0, GL_RED, GL_FLOAT, nullptr);
            glClearTexImage(tracks, 0, GL_RG, GL_FLOAT, nullptr);
            atm.sun = normalize(vec3(-.52, .32, -.78));
            atm.car = {252, 7, 0};
            atm.length = 1583.25f;
        }
        depth = program("scene.vert", "depth.frag");
        post = program("quad.vert", "post.frag");
        glCreateVertexArrays(1, &empty);
        // The same image may be referenced in both color and linear data roles.
        ids.resize(2 * map.images.size());
        std::vector<bool> used(ids.size());
        for (auto &b : map.batches) {
            for (int i : {b.color, b.emission})
                if (i >= 0)
                    used.at(i * 2 + 1) = true;
            for (int i : {b.normal, b.occlusion, b.mr})
                if (i >= 0)
                    used.at(i * 2) = true;
        }
        for (size_t i = 0; i < ids.size(); ++i) {
            if (!used[i])
                continue;
            const auto &img = map.images[i / 2];
            int w, h, n;
            auto px = stbi_load_from_memory(img.bytes.data(), int(img.bytes.size()), &w, &h, &n, 4);
            require(px, "Image decode failed");
            auto id = ids[i] = texture(w, h, i % 2 ? GL_SRGB8_ALPHA8 : GL_RGBA8, true);
            glTextureSubImage2D(id, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
            glGenerateTextureMipmap(id);
            stbi_image_free(px);
        }
        int w, h, n;
        auto hdr = stbi_loadf("assets/sky.hdr", &w, &h, &n, 3);
        require(hdr, "Sky decode failed");
        env = texture(w, h, GL_RGB16F, true);
        glTextureSubImage2D(env, 0, 0, 0, w, h, GL_RGB, GL_FLOAT, hdr);
        glGenerateTextureMipmap(env);
        if (!outdoor) {
            auto coeff = projectSky(hdr, w, h);
            glProgramUniform3fv(surface, 34, 9, value_ptr(coeff[0]));
        }
        glTextureParameteri(env, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        stbi_image_free(hdr);
        for (size_t i = 0; i < meshes.size(); i++) {
            meshes[i].init(map.batches[i], ids);
            hasWater |= meshes[i].kind==1;
            if (!lodge && !outdoor && meshes[i].kind != 1)
                meshes[i].kind = 0;
        }
        vec3 sun = normalize(vec3(-.72, .39, -.56));
        lightVP = ortho(-48.f, 48.f, -48.f, 48.f, 1.f, 220.f) * lookAt(sun * 110.f, vec3(0), vec3(0, 1, 0));
    }
    void destroy() {
        glDeleteTextures(1,&vapor); glDeleteProgram(temporal);
        glDeleteTextures(1, &wave);
        glDeleteTextures(1, &tracks);
        glDeleteBuffers(1, &particleBuffer);
        if (vfx)
            glDeleteProgram(vfx);
        glDeleteTextures(GLsizei(ids.size()), ids.data());
        glDeleteTextures(1, &env);
        glDeleteVertexArrays(1, &empty);
        for (auto p : {surface, sky, depth, post})
            glDeleteProgram(p);
    }

  public:
    ~GLRenderer() override { destroy(); }
    void atmosphere(const Atmosphere &state) override {
        if (!outdoor)
            return;
        driving = true;
        atm = state;
        if (atm.waves.size() == Atmosphere::grid * Atmosphere::grid)
            glTextureSubImage2D(wave, 0, 0, 0, Atmosphere::grid, Atmosphere::grid, GL_RED, GL_FLOAT,
                                atm.waves.data());
        if (atm.tracks.size() == 2 * Atmosphere::bins)
            glTextureSubImage2D(tracks, 0, 0, 0, Atmosphere::bins, 1, GL_RG, GL_FLOAT, atm.tracks.data());
    }
    Stats draw(const Camera &c, int w, int h, float time) override {
        auto start = std::chrono::steady_clock::now();
        timer.begin();
        auto &o = c.graphics;
        auto profile = levels.at(o.quality < 0 ? opt.quality : o.quality);
        turbidity = o.water;
        int div = profile.reflectionDivisor;
        if (shadow.w != profile.resolution) {
            baked = false;
            lastVP = mat4(0);
            const int size = profile.resolution;
            shadow.resize(size, size, 0);
            glTextureParameteri(shadow.depth, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
            glTextureParameteri(shadow.depth, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        }

        if (w != scene.w || h != scene.h)
            lastVP = mat4(0);
        mirror.resize(std::max(1, w / div), std::max(1, h / div), GL_RGBA16F);
        refractWater = profile.resolution >= 1536;
        if (!refractWater && opaque.fbo)
            opaque.release();
        bool useTAA=o.taa && profile.resolution>=1536;
        if(!useTAA || w!=scene.w || h!=scene.h || time<previousTime || time-previousTime>.22f ||
           distance(c.eye,lastCamera.eye)>3.f || abs(c.fov-lastCamera.fov)>6.f ||
           c.graphics.quality!=lastCamera.graphics.quality ||
           dot(normalize(c.target-c.eye),normalize(lastCamera.target-lastCamera.eye))<.94f) validHistory=false;
        if(!validHistory)sampleIndex=0;
        if(useTAA){history.resize(w,h,GL_RGBA8);current.resize(w,h,GL_RGBA8,false);}
        else if(history.fbo){history.release();current.release();}
        scene.resize(w,h,GL_RGBA16F,true,profile.samples>0);
        float steps=profile.samples>=16?14.f:profile.samples>=10?8.f:profile.samples>0?4.f:0.f;
        glProgramUniform3f(sky,19,steps,o.clouds,o.wind);
        if(!outdoor){
            glProgramUniform4f(sky,17,-.1744f,.1744f,-.969f,time);
            if(steps>0 && o.clouds>0 && (time!=previousTime || lastCamera.graphics.clouds!=o.clouds || lastCamera.graphics.wind!=o.wind))
                lastVP=mat4(0);
        }
        final.resize(w, h, GL_RGBA8, false);
        auto vp =
            perspective(radians(c.fov), float(w) / h, .09f, 1400.f) * lookAt(c.eye, c.target, vec3(0, 1, 0));
        if (outdoor) {
            if (!driving) {
                atm.sun = sunAt(c.sky.hour);
                atm.rain = c.sky.rain;
                atm.snow = c.sky.snow;
                atm.mist = c.sky.fog;
                atm.wet = c.sky.wet;
                atm.cover = c.sky.cover;
                for (auto &m : meshes)
                    if (m.kind == 15 && m.original.size() == 1 && !m.transforms.empty()) {
                        auto pose = m.transforms.front().model;
                        atm.car = vec3(pose[3]);
                        atm.heading = -normalize(vec3(pose[2]));
                        break;
                    }
            }
            lights.clear();
            for (auto &m : meshes)
                if (m.kind == 17 && m.original.size() > 2)
                    for (auto &a : m.transforms)
                        lights.emplace_back(a.model * vec4(-2.21, 6.21, 0, 1));
            std::sort(lights.begin(), lights.end(),
                      [&](vec3 a, vec3 b) { return distance(a, atm.car) < distance(b, atm.car); });
            vec3 source = atm.sun.y < -.05f ? -atm.sun : atm.sun;
            source.y = std::max(.09f, source.y);
            vec3 center = atm.car + atm.heading * 16.f;
            lightVP = ortho(-56.f, 56.f, -56.f, 56.f, 1.f, 340.f) *
                      lookAt(center + normalize(source) * 170.f, center, vec3(0, 1, 0));
            vec4 origin = lightVP * vec4(0, 0, 0, 1);
            vec2 grid = vec2(origin) * float(shadow.w) * .5f;
            vec2 shift = (glm::round(grid) - grid) * 2.f / float(shadow.w);
            lightVP[3] += vec4(shift, 0, 0);
            baked = false;
            lastVP = mat4(0);
        }
        if (!outdoor)
            localLights();
        if (profile.resolution >= 2048) {
            vec3 dir = outdoor ? (atm.sun.y < -.05f ? -atm.sun : atm.sun) : vec3(-.72, .39, -.56);
            dir.y = std::max(.09f, dir.y);
            Cascades next;
            next.fit(c, float(w) / h, normalize(dir), profile.resolution, 180.f);
            for (int i = 0; i < 4; i++) {
                auto &target = cascadeMaps[i];
                if (!baked || target.w != profile.resolution || splits.transforms[i] != next.transforms[i]) {
                    target.resize(profile.resolution, profile.resolution, 0);
                    glTextureParameteri(target.depth, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                    glTextureParameteri(target.depth, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                    render(target, next.transforms[i], c.eye, 2, time);
                }
            }
            cascadeSize = profile.resolution;
            splits = next;
        } else if (cascadeSize) {
            for (auto &target : cascadeMaps)
                target.release();
            cascadeSize = 0;
        }
        if (!baked) {
            render(shadow, lightVP, c.eye, 2, time);
            baked = true;
        }
        if (vp != lastVP && hasWater) {
            render(mirror, scale(vp, vec3(1, -1, 1)), c.eye * vec3(1, -1, 1), 1, time);
            lastVP = vp;
        }
        // Local tangent plane for puddles. Keep the unperturbed lake mirror separate.
        if (outdoor && atm.wet > .01f) {
            roadMirror.resize(std::max(1, w / 2), std::max(1, h / 2), GL_RGBA16F);
            vec3 up = normalize(cross(cross(atm.heading, vec3(0, 1, 0)), atm.heading));
            vec4 plane(up, -dot(up, atm.car));
            mat4 flip = mat4(1) - 2.f * outerProduct(vec4(up, 0), plane);
            render(roadMirror, vp * flip, vec3(flip * vec4(c.eye, 1)), 3, time);
        }
        if(useTAA && validHistory){
            sampleIndex=sampleIndex%8+1;
            mat4 jitter(1);
            jitter[3].x=(2*halton(sampleIndex,2)-1)/w;
            jitter[3].y=(2*halton(sampleIndex,3)-1)/h;
            vp=jitter*vp;
        }else priorVP=vp;
        auto stats = render(scene, vp, c.eye, 0, time);
        (validHistory?current:final).bind();
        glDisable(GL_DEPTH_TEST);
        glUseProgram(post);
        glBindTextureUnit(0, scene.color);
        glBindTextureUnit(1, scene.depth);
        glBindTextureUnit(2, scene.geometry);
        glBindTextureUnit(3,scene.indirect);
        auto rotation = mat3(lookAt(c.eye, c.target, vec3(0, 1, 0)));
        glUniformMatrix3fv(4, 1, GL_FALSE, value_ptr(rotation));
        glUniform1i(7, profile.resolution>=2048 ? (profile.resolution == 4096 ? 36 : 20) : 0);
        const auto &g = c.grade;
        glUniform4f(2, o.ao, o.radius, o.contrast, o.vignette);
        glUniform3f(3, float(profile.samples), float(profile.fxaa && !validHistory), 1.f / std::tan(radians(c.fov) * .5f));
        glUniform4f(0, g.exposure, g.saturation, g.warmth, g.bloom);
        glUniform4f(1, g.focus, g.blur, g.bars, g.fade);
        glBindVertexArray(empty);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if(validHistory){
            final.bind();
            glUseProgram(temporal);
            glUniform1f(0,o.sharpen);
            glBindTextureUnit(0,current.color);
            glBindTextureUnit(1,history.color);
            glBindTextureUnit(2,scene.motion);
            glBindTextureUnit(3,history.depth);
            glDrawArrays(GL_TRIANGLES,0,3);
        }
        if(useTAA){
            glCopyImageSubData(final.color,GL_TEXTURE_2D,0,0,0,0,history.color,GL_TEXTURE_2D,0,0,0,0,w,h,1);
            glCopyImageSubData(scene.depth,GL_TEXTURE_2D,0,0,0,0,history.depth,GL_TEXTURE_2D,0,0,0,0,w,h,1);
            for(auto &m:meshes) for(auto &a:m.transforms) a.prior=a.model;
        }
        validHistory=useTAA;
        priorVP=vp; previousTime=time; lastCamera=c;
        stats.gpuMs = timer.end();
        stats.cpuMs =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        require(glGetError() == GL_NO_ERROR, "OpenGL draw error");
        return stats;
    }
    uintptr_t preview() const override { return final.color; }
    void sync(const std::vector<Placement> &placements) override {
        if (synced && previous == placements)
            return;
        // Preserve the static forest transforms while the car moves.
        for (auto &m : meshes) {
            if (synced && previous.size() == placements.size()) {
                bool changed = false;
                for (size_t i = 0; i < placements.size(); ++i)
                    if ((previous[i].source == m.source || placements[i].source == m.source) &&
                        previous[i] != placements[i]) {
                        changed = true;
                        break;
                    }
                if (!changed)
                    continue;
            }
            auto old=std::move(m.transforms);
            m.transforms.clear();
            m.bounds.clear();
            for (auto &p : placements)
                if (p.source == m.source) {
                    if (p.single)
                        m.append(p.world, p.color);
                    else
                        for (auto &local : m.original)
                            m.append(p.world * local, p.color);
                }
            if(m.transforms.size()==old.size()){
                for(size_t i=0;i<old.size();++i)m.transforms[i].prior=old[i].prior;
            }else validHistory=false;
        }
        previous = placements;
        synced = true;
        baked = false;
        lastVP = mat4(0);
    }
    void present() override {
        glBlitNamedFramebuffer(final.fbo, 0, 0, 0, final.w, final.h, 0, 0, final.w, final.h,
                               GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    void save(const std::filesystem::path &path) override {
        std::vector<unsigned char> png(size_t(final.w) * final.h * 4);
        glGetTextureImage(final.color, 0, GL_RGBA, GL_UNSIGNED_BYTE, GLsizei(png.size()), png.data());
        stbi_flip_vertically_on_write(1);
        require(glGetError() == GL_NO_ERROR &&
                    stbi_write_png(path.string().c_str(), final.w, final.h, 4, png.data(), 4 * final.w),
                "Screenshot failed");
    }
};
} // namespace
std::unique_ptr<Renderer> createOpenGL(const Map &map, Settings settings) {
    return std::make_unique<GLRenderer>(map, settings);
}

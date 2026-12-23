#include "Renderer.hpp"
#include <algorithm>
#include <array>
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
GLuint program(std::string v, std::string f) {
    GLuint id = glCreateProgram();
    char log[4096];
    int ok;
    for (auto file : {v, f}) {
        std::ifstream in("shaders/" + file);
        require(bool(in), "Missing " + file);
        std::string source((std::istreambuf_iterator<char>(in)), {});
        auto ptr = source.c_str();
        auto s = glCreateShader(file == v ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
        glShaderSource(s, 1, &ptr, nullptr);
        glCompileShader(s);
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            glGetShaderInfoLog(s, sizeof log, nullptr, log);
            throw std::runtime_error(file + ": " + log);
        }
        glAttachShader(id, s);
        glDeleteShader(s);
    }
    glLinkProgram(id);
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(id, sizeof log, nullptr, log);
        throw std::runtime_error(log);
    }
    return id;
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
    GLuint fbo = 0, color = 0, depth = 0;
    void release() {
        glDeleteTextures(1, &color);
        glDeleteTextures(1, &depth);
        glDeleteFramebuffers(1, &fbo);
        color = depth = fbo = 0;
    }
    ~Target() { release(); }
    void resize(int width, int height, GLenum format, bool z = true) {
        if (w == width && h == height)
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
};
struct Mesh {
    int source;
    vec3 center;
    float radius;
    std::vector<mat4> original;
    void append(mat4 m, vec4 color) {
        float s = std::max({length(vec3(m[0])), length(vec3(m[1])), length(vec3(m[2]))});
        bounds.emplace_back(vec3(m * vec4(center, 1)), radius * s);
        transforms.push_back({m, color});
    }
    GLuint vao = 0, vbo = 0, ibo = 0, instances = 0, col = 0, nrm = 0;
    int count = 0, kind = 0;
    vec3 tint;
    float rough;
    std::vector<Instance> transforms;
    std::vector<vec4> bounds;
    void init(const Batch &b, const std::vector<GLuint> &ids) {
        tint = b.tint;
        rough = b.roughness;
        kind = b.name == "Water"           ? 1
               : b.name.starts_with("Fir") ? 2
               : b.name == "Alpine"        ? 3
               : b.name == "Light"         ? 4
               : b.name == "Shore"         ? 5
                                           : 0;
        col = b.color >= 0 ? ids.at(b.color) : 0;
        nrm = b.normal >= 0 ? ids.at(b.normal) : 0;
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
    Target shadow, mirror, scene, final;
    GLuint surface, sky, post, depth, empty, env;
    mat4 lightVP;
    bool baked = false;
    mat4 lastVP{0};
    Stats render(Target &target, mat4 vp, vec3 eye, int pass, float time) {
        target.bind();
        Stats stats;
        glDisable(GL_CULL_FACE);
        if (pass != 2) {
            glDisable(GL_DEPTH_TEST);
            glUseProgram(sky);
            glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(inverse(vp)));
            glUniform3fv(4, 1, value_ptr(eye));
            glBindTextureUnit(2, env);
            glBindVertexArray(empty);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glUseProgram(pass == 2 ? depth : surface);
        glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(vp));
        if (pass != 2) {
            glUniformMatrix4fv(4, 1, GL_FALSE, value_ptr(lightVP));
            glUniform3fv(8, 1, value_ptr(eye));
            glUniform1i(9, pass);
            glUniform1f(10, time);
            glUniform2f(11, float(target.w), float(target.h));
            glBindTextureUnit(3, shadow.depth);
            glBindTextureUnit(4, pass ? 0 : mirror.color);
        }
        Frustum frustum(vp);
        for (auto &m : meshes) {
            if ((pass != 0 && m.kind == 1) || (pass == 2 && m.kind == 3))
                continue;
            stats.submitted += m.transforms.size();
            visible.clear();
            for (size_t i = 0; i < m.transforms.size(); i++)
                if (!opt.cull || frustum.contains(m.bounds[i]))
                    visible.push_back(m.transforms[i]);
            if (visible.empty())
                continue;
            stats.draws++;
            stats.instances += visible.size();
            stats.triangles += m.count / 3 * visible.size();
            glNamedBufferData(m.instances, visible.size() * sizeof(Instance), visible.data(), GL_STREAM_DRAW);
            glBindTextureUnit(0, m.col);
            glBindTextureUnit(1, m.nrm);
            glUniform1i(12, m.kind);
            if (pass != 2) {
                glUniform3fv(13, 1, value_ptr(m.tint));
                glUniform1f(14, m.rough);
                glUniform1i(15, m.col != 0);
                glUniform1i(16, m.nrm != 0);
            }
            glBindVertexArray(m.vao);
            glDrawElementsInstanced(GL_TRIANGLES, m.count, GL_UNSIGNED_INT, nullptr, GLsizei(visible.size()));
        }
        return stats;
    }

  public:
    GLRenderer(const Map &map, Settings s) : opt(s), meshes(map.batches.size()) {
        surface = program("scene.vert", "surface.frag");
        sky = program("quad.vert", "sky.frag");
        depth = program("scene.vert", "depth.frag");
        post = program("quad.vert", "post.frag");
        glCreateVertexArrays(1, &empty);
        for (const auto &img : map.images) {
            int w, h, n;
            auto px = stbi_load_from_memory(img.bytes.data(), int(img.bytes.size()), &w, &h, &n, 4);
            require(px, "Image decode failed");
            auto id = texture(w, h, GL_RGBA8, true);
            ids.push_back(id);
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
        stbi_image_free(hdr);
        for (size_t i = 0; i < meshes.size(); i++)
            meshes[i].init(map.batches[i], ids);
        const int size = opt.balanced ? 1536 : 4096;
        shadow.resize(size, size, 0);
        glTextureParameteri(shadow.depth, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTextureParameteri(shadow.depth, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        vec3 sun = normalize(vec3(-.72, .39, -.56));
        lightVP = ortho(-48.f, 48.f, -48.f, 48.f, 1.f, 220.f) * lookAt(sun * 110.f, vec3(0), vec3(0, 1, 0));
    }
    ~GLRenderer() override {
        glDeleteTextures(GLsizei(ids.size()), ids.data());
        glDeleteTextures(1, &env);
        glDeleteVertexArrays(1, &empty);
        for (auto p : {surface, sky, depth, post})
            glDeleteProgram(p);
    }
    Stats draw(const Camera &c, int w, int h, float time) override {
        int div = opt.balanced ? 2 : 1;
        if (w != scene.w || h != scene.h)
            lastVP = mat4(0);
        mirror.resize(std::max(1, w / div), std::max(1, h / div), GL_RGBA16F);
        scene.resize(w, h, GL_RGBA16F);
        final.resize(w, h, GL_RGBA8, false);
        auto vp =
            perspective(radians(c.fov), float(w) / h, .09f, 1400.f) * lookAt(c.eye, c.target, vec3(0, 1, 0));
        if (!baked) {
            render(shadow, lightVP, c.eye, 2, time);
            baked = true;
        }
        if (vp != lastVP) {
            render(mirror, scale(vp, vec3(1, -1, 1)), c.eye * vec3(1, -1, 1), 1, time);
            lastVP = vp;
        }
        auto stats = render(scene, vp, c.eye, 0, time);
        final.bind();
        glDisable(GL_DEPTH_TEST);
        glUseProgram(post);
        glBindTextureUnit(0, scene.color);
        glBindTextureUnit(1, scene.depth);
        const auto &g = c.grade;
        glUniform4f(0, g.exposure, g.saturation, g.warmth, g.bloom);
        glUniform4f(1, g.focus, g.blur, g.bars, g.fade);
        glBindVertexArray(empty);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        require(glGetError() == GL_NO_ERROR, "OpenGL draw error");
        return stats;
    }
    uintptr_t preview() const override { return final.color; }
    void sync(const std::vector<Placement> &placements) override {
        if (synced && previous == placements)
            return;
        previous = placements;
        synced = true;
        for (auto &m : meshes) {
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
        }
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

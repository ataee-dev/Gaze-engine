#include "Scene.hpp"
#include <glad/gl.h>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <algorithm>
#include <imgui/imstb_truetype.h>
#include <map>
#ifndef _WIN32
#include <dlfcn.h>
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace gaze {
namespace {
struct Vertex {
    float x, y, u, v;
    glm::vec4 color;
};
std::vector<uint32_t> visual(const std::string &text) {
    std::vector<uint32_t> points;
    bool rtl = false;
    for (size_t i = 0; i < text.size();) {
        unsigned c = (unsigned char)text[i++];
        int n = (c < 128) ? 0 : c < 224 ? 1 : c < 240 ? 2 : 3;
        c &= n ? (1 << (6 - n)) - 1 : 127;
        while (n-- && i < text.size())
            c = c * 64 + (text[i++] & 63);
        rtl |= c >= 0x600 && c < 0x700;
        points.push_back(c);
    }
#ifndef _WIN32
    if (rtl) {
        using Bidi = int (*)(const uint32_t *, int, uint32_t *, uint32_t *, int *, int *, uint8_t *);
        static auto so = dlopen("libfribidi.so.0", RTLD_NOW | RTLD_LOCAL);
        static auto convert = so ? reinterpret_cast<Bidi>(dlsym(so, "fribidi_log2vis")) : nullptr;
        if (convert) {
            auto out = points;
            uint32_t dir = 0x40;
            if (convert(points.data(), int(points.size()), &dir, out.data(), nullptr, nullptr, nullptr))
                return out;
        }
    }
#else
    if (rtl) {
        // Resolve the Windows 10+ platform ICU API from System32. Shape logical
        // Arabic characters before reordering so embedded Latin runs stay LTR.
        static auto library = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!library)
            return points;
        using Shape = int32_t (*)(const char16_t *, int32_t, char16_t *, int32_t, uint32_t, int32_t *);
        using Open = void *(*)();
        using Close = void (*)(void *);
        using Para = void (*)(void *, const char16_t *, int32_t, uint8_t, uint8_t *, int32_t *);
        using Write = int32_t (*)(void *, char16_t *, int32_t, uint16_t, int32_t *);
        static auto shape = reinterpret_cast<Shape>(GetProcAddress(library, "u_shapeArabic"));
        static auto open = reinterpret_cast<Open>(GetProcAddress(library, "ubidi_open"));
        static auto close = reinterpret_cast<Close>(GetProcAddress(library, "ubidi_close"));
        static auto set = reinterpret_cast<Para>(GetProcAddress(library, "ubidi_setPara"));
        static auto write = reinterpret_cast<Write>(GetProcAddress(library, "ubidi_writeReordered"));
        if (shape && open && close && set && write) {
            std::u16string logical;
            for (auto cp : points)
                logical.push_back(cp <= 0xffff ? char16_t(cp) : u'?');
            std::vector<char16_t> shaped(logical.size() * 2 + 4), ordered(shaped.size());
            int32_t err = 0;
            auto n = shape(logical.data(), int32_t(logical.size()), shaped.data(), int32_t(shaped.size()), 8,
                           &err);
            if (err <= 0) {
                if (auto context = open()) {
                    set(context, shaped.data(), n, 0xfe, nullptr, &err);
                    int32_t written =
                        err <= 0 ? write(context, ordered.data(), int32_t(ordered.size()), 2, &err) : 0;
                    close(context);
                    if (err <= 0 && written > 0 && written <= int(ordered.size()))
                        return std::vector<uint32_t>(ordered.begin(), ordered.begin() + written);
                }
            }
        }
    }
#endif
    return points;
}
struct Canvas {
    GLuint program = 0, vao = 0, vbo = 0, atlas = 0;
    std::map<unsigned, stbtt_packedchar> glyph;
    static constexpr int extent = 2048;
    static constexpr float size = 54;
    void init() {
        const auto font = readText("assets/fonts/DejaVuSans.ttf");
        std::vector<unsigned char> data(extent * extent);
        stbtt_pack_context pack;
        stbtt_PackBegin(&pack, data.data(), extent, extent, 0, 1, nullptr);
        for (auto [first, last] : {std::pair{32, 126}, {0x600, 0x6ff}, {0xfb50, 0xfbff}, {0xfe70, 0xfefc}}) {
            std::vector<stbtt_packedchar> range(last - first + 1);
            if (!stbtt_PackFontRange(&pack, (const unsigned char *)font.data(), 0, size, first,
                                     int(range.size()), range.data())) {
                stbtt_PackEnd(&pack);
                throw std::runtime_error("HUD atlas full");
            }
            for (int i = first; i <= last; i++)
                glyph[i] = range[i - first];
        }
        stbtt_PackEnd(&pack);
        data[0] = 255;
        glCreateTextures(GL_TEXTURE_2D, 1, &atlas);
        glTextureStorage2D(atlas, 1, GL_R8, extent, extent);
        glTextureSubImage2D(atlas, 0, 0, 0, extent, extent, GL_RED, GL_UNSIGNED_BYTE, data.data());
        glTextureParameteri(atlas, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(atlas, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        const char *vs = R"(#version 450 core
        layout(location=0) in vec4 data;
        layout(location=1) in vec4 color;
        out vec2 uv;out vec4 tint;
        void main(){gl_Position=vec4(data.x/640.-1.,1.-data.y/360.,0.,1.);uv=data.zw;tint=color;})";
        const char *fs = R"(#version 450 core
        layout(binding=0) uniform sampler2D atlas;in vec2 uv;in vec4 tint;out vec4 frag;
        void main(){frag=vec4(tint.rgb,tint.a*texture(atlas,uv).r);})";
        program = glCreateProgram();
        auto attach = [&](GLenum type, const char *src) {
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            glAttachShader(program, s);
            glDeleteShader(s);
        };
        attach(GL_VERTEX_SHADER, vs);
        attach(GL_FRAGMENT_SHADER, fs);
        glLinkProgram(program);
        int ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok)
            throw std::runtime_error("Canvas shader failed");
        glCreateVertexArrays(1, &vao);
        glCreateBuffers(1, &vbo);
        glVertexArrayVertexBuffer(vao, 0, vbo, 0, sizeof(Vertex));
        for (unsigned i = 0; i < 2; i++) {
            glEnableVertexArrayAttrib(vao, i);
            glVertexArrayAttribFormat(vao, i, 4, GL_FLOAT, GL_FALSE, 16 * i);
            glVertexArrayAttribBinding(vao, i, 0);
        }
    }
};
} // namespace
void drawCanvas(Renderer &renderer, const Frame &frame, int width, int height) {
    if (frame.canvas.empty())
        return;
    static thread_local Canvas ui;
    if (!ui.program || !glIsProgram(ui.program))
        ui.init();
    std::vector<Vertex> buffer;
    constexpr float flat = .5f / Canvas::extent;
    for (auto &c : frame.canvas) {
        auto quad = [&](float x, float y, float a, float b, float u, float v, float u2, float v2) {
            buffer.insert(buffer.end(), {{x, y, u, v, c.color},
                                         {a, y, u2, v, c.color},
                                         {a, b, u2, v2, c.color},
                                         {x, y, u, v, c.color},
                                         {a, b, u2, v2, c.color},
                                         {x, b, u, v2, c.color}});
        };
        if (c.text.empty()) {
            quad(c.x, c.y, c.x + c.w, c.y + c.h, flat, flat, flat, flat);
            continue;
        }
        auto sequence = visual(c.text);
        float k = c.h / Canvas::size;
        float x = c.x, y = c.y + c.h * .8f;
        for (auto point : sequence) {
            if (point == 0xfeff)
                continue;
            if (point == '\n') {
                x = c.x;
                y += c.h * 1.1f;
                continue;
            }
            if (!ui.glyph.contains(point))
                point = '?';
            auto &g = ui.glyph.at(point);
            if (c.w > 0 && x > c.x && x + g.xadvance * k > c.x + c.w) {
                x = c.x;
                y += c.h * 1.1f;
            }
            float e = Canvas::extent;
            quad(x + k * g.xoff, y + k * g.yoff, x + k * g.xoff2, y + k * g.yoff2, g.x0 / e, g.y0 / e,
                 g.x1 / e, g.y1 / e);
            x += g.xadvance * k;
        }
    }
    GLint old[4], fb, prog, vao, unit, src, dst, sa, da;
    glGetIntegerv(GL_VIEWPORT, old);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fb);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegeri_v(GL_TEXTURE_BINDING_2D, 0, &unit);
    glGetIntegerv(GL_BLEND_SRC_RGB, &src);
    glGetIntegerv(GL_BLEND_DST_RGB, &dst);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &sa);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &da);
    auto blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST), cull = glIsEnabled(GL_CULL_FACE),
         scissor = glIsEnabled(GL_SCISSOR_TEST);
    GLuint fbo;
    glCreateFramebuffers(1, &fbo);
    glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, GLuint(renderer.preview()), 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
    glUseProgram(ui.program);
    const int w = std::min(width, height * 16 / 9), h = std::min(height, width * 9 / 16);
    glViewport((width - w) / 2, (height - h) / 2, w, h);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glNamedBufferData(ui.vbo, buffer.size() * sizeof(Vertex), buffer.data(), GL_STREAM_DRAW);
    glBindTextureUnit(0, ui.atlas);
    glBindVertexArray(ui.vao);
    glDrawArrays(GL_TRIANGLES, 0, int(buffer.size()));
    glBindTextureUnit(0, unit);
    glBindVertexArray(vao);
    glUseProgram(prog);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb);
    glDeleteFramebuffers(1, &fbo);
    glViewport(old[0], old[1], old[2], old[3]);
    glBlendFuncSeparate(src, dst, sa, da);
    if (!blend)
        glDisable(GL_BLEND);
    if (depth)
        glEnable(GL_DEPTH_TEST);
    if (cull)
        glEnable(GL_CULL_FACE);
    if (scissor)
        glEnable(GL_SCISSOR_TEST);
}
} // namespace gaze

#include "Renderer.hpp"
#include <glad/gl.h>
#ifdef __linux__
#include <glad/egl.h>
#endif
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
using namespace glm;
namespace fs = std::filesystem;
struct Display {
    GLFWwindow *win = nullptr;
#ifdef __linux__
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLContext ctx = EGL_NO_CONTEXT;
#endif
    void start(int w, int h, bool offscreen) {
#ifdef __linux__
        if (offscreen) {
            setenv("EGL_PLATFORM", "surfaceless", 1);
            if (!gladLoaderLoadEGL(nullptr))
                throw std::runtime_error("Missing EGL runtime");
            display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
            if (!eglInitialize(display, nullptr, nullptr) || !gladLoaderLoadEGL(display) ||
                !eglBindAPI(EGL_OPENGL_API))
                throw std::runtime_error("Cannot initialize headless EGL OpenGL");
            EGLint attrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
                              EGL_NONE};
            EGLConfig config;
            EGLint count = 0;
            if (!eglChooseConfig(display, attrs, &config, 1, &count) || count < 1)
                throw std::runtime_error("No EGL config");
            EGLint profile[] = {EGL_CONTEXT_MAJOR_VERSION,
                                4,
                                EGL_CONTEXT_MINOR_VERSION,
                                5,
                                EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                                EGL_NONE};
            ctx = eglCreateContext(display, config, EGL_NO_CONTEXT, profile);
            if (!ctx || !eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx) ||
                !gladLoadGL((GLADloadfunc)eglGetProcAddress))
                throw std::runtime_error("OpenGL 4.5 EGL unavailable");
        } else
#endif
        {
            glfwSetErrorCallback([](int, const char *s) { std::cerr << s << '\n'; });
            if (!glfwInit())
                throw std::runtime_error("GLFW initialization failed");
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
            glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
            glfwWindowHint(GLFW_VISIBLE, !offscreen);
            win = glfwCreateWindow(w, h, "Solis | Fjord", nullptr, nullptr);
            if (!win)
                throw std::runtime_error("Window creation failed");
            glfwMakeContextCurrent(win);
            glfwSwapInterval(1);
            if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress))
                throw std::runtime_error("GLAD failed");
        }
        if (!GLAD_GL_VERSION_4_5)
            throw std::runtime_error("OpenGL 4.5 required");
        std::cout << glGetString(GL_RENDERER) << " | " << glGetString(GL_VERSION) << std::endl;
    }
    ~Display() {
#ifdef __linux__
        if (display) {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (ctx)
                eglDestroyContext(display, ctx);
            eglTerminate(display);
            gladLoaderUnloadEGL();
            return;
        }
#endif
        if (win)
            glfwDestroyWindow(win);
        glfwTerminate();
    }
};
int main(int argc, char **argv) try {
    Settings options;
    int w = 1280, h = 720, index = 0;
    fs::path file;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        auto next = [&]() {
            if (++i >= argc)
                throw std::runtime_error("Missing argument");
            return argv[i];
        };
        if (arg == "--capture")
            file = fs::absolute(next());
        else if (arg == "--size") {
            w = std::stoi(next());
            h = std::stoi(next());
        } else if (arg == "--view")
            index = std::stoi(next()) - 1;
        else if (arg == "--balanced")
            options.balanced = true;
        else if (arg == "--unculled")
            options.cull = false;
        else
            throw std::runtime_error("Unknown option " + arg);
    }
    if (w < 64 || h < 64 || w > 8192 || h > 8192 || index < 0 || index >= 3)
        throw std::runtime_error("Use sizes 64..8192, views 1..3");
    if (!fs::exists("assets/Solis.glb"))
        fs::current_path(fs::absolute(argv[0]).parent_path());
    const std::array<Camera, 3> views{{{{0, 2.1, 18}, {-1, 3.55, -10}, 44},
                                       {{-8, 2.3, 6}, {5.4, 3.63, -10}, 39},
                                       {{-6, 9, 25}, {-.5, 4.2, -13}, 42}}};
    Camera camera = views[index];
    Display display;
    display.start(w, h, !file.empty());
    auto renderer = createOpenGL(Map("assets/Solis.glb"), options);
    if (!file.empty()) {
        auto start = std::chrono::steady_clock::now();
        auto stats = renderer->draw(camera, w, h, 0.f);
        glFinish();
        std::cout << "Main pass: " << stats.draws << " draws, " << stats.instances << "/" << stats.submitted
                  << " instances, " << stats.triangles << " triangles. All passes (cold): "
                  << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
                  << " s\n";
        renderer->save(file);
        std::cout << "Saved " << file << '\n';
        return 0;
    }
    auto win = display.win;
    glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    double x, y;
    glfwGetCursorPos(win, &x, &y);
    auto prev = glfwGetTime();
    bool snap = false;
    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        glfwGetFramebufferSize(win, &w, &h);
        if (w < 1 || h < 1) {
            glfwWaitEvents();
            continue;
        }
        double now = glfwGetTime();
        float dt = float(std::min(.15, now - prev));
        prev = now;
        auto key = [&](int k) { return glfwGetKey(win, k) == GLFW_PRESS; };
        if (key(GLFW_KEY_ESCAPE))
            break;
        double X, Y;
        glfwGetCursorPos(win, &X, &Y);
        vec3 dir = normalize(camera.target - camera.eye);
        float yaw = atan2(dir.x, -dir.z) + float(X - x) * .002f;
        float pitch = clamp(asin(dir.y) + float(y - Y) * .002f, -1.54f, 1.54f);
        x = X;
        y = Y;
        dir = {sin(yaw) * cos(pitch), sin(pitch), -cos(yaw) * cos(pitch)};
        vec3 up(0, 1, 0);
        camera.eye +=
            dt * (key(GLFW_KEY_LEFT_SHIFT) ? 18.f : 4.f) *
            (dir * float(key('W') - key('S')) + normalize(cross(dir, up)) * float(key('D') - key('A')) +
             up * float(key('E') - key('Q')));
        camera.eye.y = std::max(camera.eye.y, .12f);
        camera.target = camera.eye + dir;
        for (int j = 0; j < 3; j++)
            if (key('1' + j))
                camera = views[j];
        renderer->draw(camera, w, h, float(now));
        if (key(GLFW_KEY_F12) && !snap)
            renderer->save("Solis-" + std::to_string(int(now * 1000)) + ".png");
        snap = key(GLFW_KEY_F12);
        renderer->present();
        glfwSwapBuffers(win);
    }
    return 0;
} catch (const std::exception &e) {
    std::cerr << "Solis: " << e.what() << '\n';
    return 1;
}

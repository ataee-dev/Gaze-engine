#pragma once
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

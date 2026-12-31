#pragma once
#include "Runtime.hpp"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
namespace gaze {
inline float control(GLFWwindow *window, int code) {
    if (!window || !glfwGetWindowAttrib(window, GLFW_FOCUSED))
        return 0;
    if (code >= 32 && code <= GLFW_KEY_LAST)
        return glfwGetKey(window, code) == GLFW_PRESS ? 1.f : 0.f;
    if (code >= 400 && code <= 400 + GLFW_MOUSE_BUTTON_LAST)
        return glfwGetMouseButton(window, code - 400) == GLFW_PRESS ? 1.f : 0.f;
    // Virtual thumbstick relative to window centre, gated by a mouse button in the project.
    if (code >= 608 && code < 612) {
        double x,y;
        int w,h;
        glfwGetCursorPos(window,&x,&y);
        glfwGetWindowSize(window,&w,&h);
        double v=code<610 ? 2*x/std::max(1,w)-1 : 2*y/std::max(1,h)-1;
        return std::clamp(float(v)*(code%2 ? -1.f : 1.f),0.f,1.f);
    }
    GLFWgamepadstate state{};
    if (!glfwGetGamepadState(GLFW_JOYSTICK_1, &state))
        return 0;
    if (code >= 500 && code <= 500 + GLFW_GAMEPAD_BUTTON_LAST)
        return state.buttons[code - 500] ? 1.f : 0.f;
    if (code >= 600 && code < 608) {
        float v = state.axes[(code - 600) / 2] * (code % 2 ? -1 : 1);
        return std::clamp(v, 0.f, 1.f);
    }
    return 0;
}
class EffectsMixer {
    struct Voice {
        float age = 0, phase = 0, left = 0, right = 0;
        EffectSound sound;
    };
    Voice voices[32]{};
    unsigned cursor = 0;
    struct Oscillator {
        AudioLayer target;
        float phase=0, hz=0, gain=0, pan=0, low=0;
    };
    std::array<Oscillator,8> oscillators{};
    unsigned random=39721, index=0;
    std::array<float,4096> reflectionsL{}, reflectionsR{};
    bool ambient=false;

  public:
    void submit(const Frame &);
    void render(float *stereo, unsigned frames);
};
class AudioOutput {
    struct Impl;
    std::unique_ptr<Impl> output;

  public:
    AudioOutput();
    ~AudioOutput();
    void play(const Frame &);
};
} // namespace gaze

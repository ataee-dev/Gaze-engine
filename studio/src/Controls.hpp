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
    GLFWgamepadstate state{};
    if (!glfwGetGamepadState(GLFW_JOYSTICK_1, &state))
        return 0;
    if (code >= 500 && code <= 500 + GLFW_GAMEPAD_BUTTON_LAST)
        return state.buttons[code - 500] ? 1.f : 0.f;
    if (code >= 600 && code < 608) {
        float v = state.axes[(code - 600) / 2] * (code % 2 ? -1 : 1);
        return std::clamp((v - .18f) / .82f, 0.f, 1.f);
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

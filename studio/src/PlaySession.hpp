#pragma once
#include "Runtime.hpp"
#include "World06.hpp"

namespace gaze {
// A Play transaction owns its runtime, timeline and copy of the authoring document.
// Paused sessions do not call Lua until a step is requested. Save data stays in memory.
class PlaySession {
    const Project scene;

  public:
    Runtime runtime;
    game::FixedClock clock;
    Frame frame;
    explicit PlaySession(const Project &author) : scene(author) {
        if (!runtime.compileProject(scene))
            throw std::runtime_error(runtime.messages.back());
        frame = runtime.evaluate(scene, 0);
        if (!runtime.healthy())
            throw std::runtime_error(runtime.messages.back());
    }
    void update(double dt, bool step, const std::function<void(const Frame &)> &sound = {}) {
        clock.advance(
            dt,
            [&](double seconds) {
                frame = runtime.evaluate(scene, float(seconds));
                if (!runtime.healthy())
                    throw std::runtime_error(runtime.messages.back());
                if (sound && !clock.paused)
                    sound(frame);
            },
            step);
    }
};
} // namespace gaze

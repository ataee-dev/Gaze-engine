#pragma once
#include <array>
#include <glad/gl.h>

// Never wait on an in-flight frame. Drop samples when all slots are occupied.
class GpuTimer {
    struct Slot {
        GLuint id;
        bool pending = false;
        unsigned long long frame = 0;
    };
    std::array<Slot, 4> slots{};
    Slot *active = nullptr;
    unsigned long long frame = 0, latest = 0;
    double ms = -1;

  public:
    GpuTimer() {
        for (auto &s : slots)
            glGenQueries(1, &s.id);
    }
    ~GpuTimer() {
        for (auto &s : slots)
            glDeleteQueries(1, &s.id);
    }
    void begin() {
        ++frame;
        for (auto &s : slots) {
            if (s.pending) {
                GLint ready = 0;
                glGetQueryObjectiv(s.id, GL_QUERY_RESULT_AVAILABLE, &ready);
                if (!ready)
                    continue;
                GLuint64 ns;
                glGetQueryObjectui64v(s.id, GL_QUERY_RESULT, &ns);
                // Drivers can report an uninitialized timestamp on the first frame.
                if (s.frame > 1 && s.frame > latest) {
                    latest = s.frame;
                    ms = double(ns) * 1.e-6;
                }
                s.pending = false;
            }
            active = &s;
        }
        if (active)
            glBeginQuery(GL_TIME_ELAPSED, active->id);
    }
    double end() {
        if (active) {
            glEndQuery(GL_TIME_ELAPSED);
            active->pending = true;
            active->frame = frame;
            active = nullptr;
        }
        return ms;
    }
};

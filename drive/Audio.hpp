#pragma once
#include "Simulation.hpp"
#include <atomic>
#include <memory>

namespace pass {
class Sound {
    struct Output;
    std::unique_ptr<Output> device;
    std::atomic<float> pitch{28}, load{0}, slip{0}, road{0}, rain{0}, contact{0}, gain{1};
    float frequency = 28, phase = 0, volume = 0, air = 0, growl = 0, squeal = 0, power = 0;
    unsigned seed = 596;
    void render(float *, unsigned);

  public:
    Sound();
    ~Sound();
    void start();
    void update(const Race &, bool quiet = false);
    void record(Race &, bool demo, const std::filesystem::path &, int frames, int fps);
};
} // namespace pass

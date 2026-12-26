#pragma once
#include <array>
#include <stdexcept>
#include <string>

struct Quality {
    int resolution, reflectionDivisor, samples;
    bool fxaa;
};
inline constexpr std::array<Quality, 5> levels{
    {{512, 4, 0, false}, {1024, 3, 6, true}, {1536, 2, 10, true}, {2048, 1, 16, true}, {4096, 1, 24, true}}};
inline int qualityIndex(const std::string &name) {
    constexpr const char *names[] = {"low", "medium", "high", "ultra", "cinematic"};
    for (int i = 0; i < 5; i++)
        if (name == names[i])
            return i;
    throw std::runtime_error("Expected low, medium, high, ultra or cinematic");
}

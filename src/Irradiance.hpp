#pragma once
#include <array>
#include <cmath>
#include <glm/glm.hpp>

// Project the Solis latitude/longitude sky into real SH. The cosine kernel
// divided by pi scales bands 0,1,2 by 1, 2/3 and 1/4 respectively.
inline std::array<glm::vec3, 9> projectSky(const float *pixels, int w, int h) {
    std::array<glm::vec3, 9> coeff{};
    constexpr float pi = 3.14159265f;
    double sum = 0;
    for (int j = 0; j < 128; ++j) {
        float elevation = ((j + .5f) / 128 - .5f) * pi;
        float y = std::sin(elevation), r = std::cos(elevation);
        int row = glm::clamp(int((.532f - elevation / pi) * h), 0, h - 1);
        for (int i = 0; i < 256; ++i) {
            float u = (i + .5f) / 256, phi = (u - .638f) * 2 * pi;
            float x = r * std::sin(phi), z = -r * std::cos(phi);
            const float *p = pixels + 3 * (row * w + int(u * w));
            auto c = glm::vec3(p[0], p[1], p[2]) * glm::vec3(1, .89, .8) * (.16f * r);
            float basis[] = {1,
                             2 * x,
                             2 * y,
                             2 * z,
                             3.75f * x * y,
                             3.75f * y * z,
                             3.75f * z * x,
                             .9375f * (x * x - z * z),
                             .3125f * (3 * y * y - 1)};
            for (int k = 0; k < 9; ++k)
                coeff[k] += c * basis[k];
            sum += r;
        }
    }
    for (auto &c : coeff)
        c /= float(sum);
    return coeff;
}

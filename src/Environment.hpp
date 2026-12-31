#pragma once
#include <array>
#include <cmath>
#include <glm/glm.hpp>

namespace gaze {
// Integrate the scale and bias of Schlick Fresnel by importance sampling GGX.
inline auto brdfTable() {
  std::array<glm::vec2, 144> lut{};
  for (int y = 0; y < 12; y++)
    for (int x = 0; x < 12; x++) {
      float nv = (x + .5f) / 12, r = (y + .5f) / 12, a2 = r * r * r * r;
      glm::vec3 v(std::sqrt(1 - nv * nv), 0, nv);
      for (int i = 0; i < 256; i++) {
        float u = (i + .5f) / 256, phi = i * 2.39996323f;
        float z = std::sqrt((1 - u) / (1 + (a2 - 1) * u)),
              s = std::sqrt(1 - z * z);
        glm::vec3 h(s * std::cos(phi), s * std::sin(phi), z);
        float vh = glm::dot(v, h), nl = 2 * vh * z - nv;
        if (nl <= 0)
          continue;
        float g = 2 * nl * vh /
                  (z * (nl * std::sqrt(nv * nv * (1 - a2) + a2) +
                        nv * std::sqrt(nl * nl * (1 - a2) + a2)));
        float f = std::pow(1 - vh, 5.f);
        lut[y * 12 + x] += glm::vec2(1 - f, f) * (g / 256);
      }
    }
  return lut;
}
} // namespace gaze

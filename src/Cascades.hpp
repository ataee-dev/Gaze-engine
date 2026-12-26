#pragma once
#include "Renderer.hpp"
#include <array>
#include <glm/gtc/matrix_transform.hpp>

struct Cascades {
    std::array<glm::mat4, 4> transforms{};
    glm::vec4 ends{}, spans{}, viewDepth{};
    void fit(const Camera &camera, float aspect, glm::vec3 sun, int resolution, float range) {
        using namespace glm;
        vec3 forward = normalize(camera.target - camera.eye);
        viewDepth = vec4(forward, -dot(forward, camera.eye));
        const float tangent = tan(radians(camera.fov) * .5f);
        float near = .09f;
        for (int i = 0; i < 4; i++) {
            float t = (i + 1) * .25f;
            float far = mix(.09f + t * (range - .09f), .09f * std::pow(range / .09f, t), .64f);
            ends[i] = far;
            float halfDepth = (far - near) * .5f;
            vec3 center = camera.eye + forward * (near + halfDepth);
            float radius =
                ceil(sqrt(halfDepth * halfDepth + far * far * tangent * tangent * (1 + aspect * aspect)) *
                     8) /
                8;
            spans[i] = 2 * radius;
            vec3 up = abs(sun.y) > .99f ? vec3(0, 0, 1) : vec3(0, 1, 0);
            auto m = ortho(-radius, radius, -radius, radius, .1f, 900.f) *
                     lookAt(center + sun * 450.f, center, up);
            vec2 grid = vec2(m[3]) * float(resolution) * .5f;
            m[3] += vec4((round(grid) - grid) * 2.f / float(resolution), 0, 0);
            transforms[i] = m;
            near = far * .88f;
        }
    }
};

#pragma once
#include <array>
#include <glm/glm.hpp>

namespace gaze {
// Indexed in the same order as views.glsl. A texture reference can select
// different UV and sampler state even when the underlying image is shared.
enum class Slot { Base, Normal, MR, AO, Emission, Coat, CoatRough, CoatNormal,
                  Direction, Sheen, SheenRough, Specular, SpecularColor, Transmission, Thickness, Count };
struct Sampler {
    int minFilter=9987, magFilter=9729, wrapS=10497, wrapT=10497;
    bool operator==(const Sampler &) const =default;
};
struct TextureView {
    Sampler sampler;
    glm::vec2 offset{0}, scale{1};
    float rotation=0;
    int channel=0;
    bool transformed() const {
        return channel!=0 || rotation!=0 || offset!=glm::vec2(0) || scale!=glm::vec2(1);
    }
};
using Views=std::array<TextureView,size_t(Slot::Count)>;
enum class AlphaMode { Opaque, Mask, Blend };
enum class Faces { Authored, Front, Both };
}

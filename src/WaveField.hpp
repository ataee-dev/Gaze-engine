#pragma once
#include <glm/glm.hpp>
#include <complex>
#include <span>
#include <vector>

namespace gaze {
struct SeaState {
    int resolution=0,mode=0; // 1 Gerstner, 2 wind spectrum
    float amplitude=0,speed=0,heading=0,ior=1.333f;
    glm::vec3 sun{0,1,0};
    bool focus=false;
    bool operator==(const SeaState &) const =default;
};

// Four periodic planes. Displacement and breaking coverage, normal and
// horizontal Jacobian, and two RGBA packs of half-metre irradiance slices.
class WaveField {
    using Complex=std::complex<float>;
    struct Component {Complex amplitude; glm::vec2 direction; float angularFrequency;};
    std::vector<Component> initial;
    std::vector<Complex> transform;
    std::vector<glm::vec4> atlas;
    SeaState state;
    float period=0,clock=0,residue=0;
    void seed();
    void spectral(float seconds);
    void gerstner(float seconds);
    void receivers();
public:
    bool update(const SeaState &parameters,float seconds);
    float length() const {return period;}
    float imaginaryError() const {return residue;}
    std::span<const glm::vec4> data() const {return atlas;}
    static void inverse(std::span<Complex> field,int n);
};
}

#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include <stdexcept>

namespace gaze {
struct FogVolume {
    glm::vec3 low{},high{},albedo{.95f};
    float density=.04f,fade=.5f; // extinction per metre, inner edge width in metres
    void validate() const {
        if(!(density>=0 && density<=10 && fade>=0 && std::isfinite(fade)))
            throw std::invalid_argument("Invalid fog extinction or edge width");
        for(int i=0;i<3;i++)
            if(!(std::isfinite(low[i]) && std::isfinite(high[i]) && low[i]<high[i] &&
                 albedo[i]>=0 && albedo[i]<=1))throw std::invalid_argument("Invalid local fog bounds or albedo");
    }
};
}

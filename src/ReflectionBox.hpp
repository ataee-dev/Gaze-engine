#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include <stdexcept>

namespace gaze {
// Projection geometry and influence are separate. Two captures of one
// room can share walls while fading over different regions of that room.
struct ReflectionBox {
    glm::vec3 origin{}, low{}, high{}, influenceLow{}, influenceHigh{};
    float fade=.5f;
    void validate() const {
        if(!(fade>0 && std::isfinite(fade)))throw std::invalid_argument("Invalid reflection fade");
        for(int i=0;i<3;++i) {
            if(!(std::isfinite(low[i]) && std::isfinite(high[i]) &&
                 low[i]<=influenceLow[i] && influenceLow[i]<origin[i] &&
                 origin[i]<influenceHigh[i] && influenceHigh[i]<=high[i]))
                throw std::invalid_argument("Reflection origin must be inside influence and room bounds");
        }
    }
};
}

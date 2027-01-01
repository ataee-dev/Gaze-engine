#pragma once
#include <glm/glm.hpp>
#include <string>
namespace gaze {
enum Style { MeshParticle, Flame, Plume, Flare, Sparks, Rain, Exhaust, Dust, Energy, Snow };
struct Emitter {
    std::string name="Sparks";
    glm::vec3 origin{0,1,0}, velocity{0,3,0}, gravity{0,-4,0};
    glm::vec3 color{6,1.8f,.3f}, endColor{1,.05f,0};
    float spread=1.5f, size=.055f, stretch=3, life=1, start=0;
    int rate=90, seed=1, parent=0;
    bool burst=false, enabled=true;
    int style=0, links=7;
    bool collide=false;
    glm::vec3 wind{};
    float radius=1,gain=1,floor=0,restitution=.45f,turbulence=1,light=0,area=0;
};
struct ActiveEffect {
    Emitter source;
    glm::mat4 root{1};
    float elapsed=0;
};
}

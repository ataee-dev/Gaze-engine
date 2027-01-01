#pragma once
#include <glm/glm.hpp>
#include <vector>
namespace gaze {
// Model space, metres. The pole selects the knee/elbow half plane.
struct Effector {
    int tip=-1;
    glm::vec3 target{},pole{0,0,1};
    float weight=1;
    bool level=false;
};
struct PoseControls {
    int layer=-1,mask=-1, fk=-1, morph=-1,root=-1;
    float blend=0,weight=0;
    glm::vec3 euler{},offset{};
    std::vector<Effector> ik;
    bool gpu=false;
};
}

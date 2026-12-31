#pragma once
#include "Map.hpp"
#include <memory>
struct cgltf_data;

namespace gaze {
struct AnimationSource {
    size_t node,primitive;
    std::vector<uint32_t> remap;
};
struct Clip {
    std::string name;
    float duration=0;
};
struct AnimatedBatch {
    glm::mat4 world{1};
    std::vector<Vertex> vertices; // empty on rigid nodes
    glm::vec3 center{0};
    float radius=0;
};
// Immutable animation data. Sampling neither reparses the glTF nor changes
// the source map. Times in seconds clamp to the endpoints of each channel.
class Animation {
    struct Data;
    std::shared_ptr<const Data> data;
    std::vector<Clip> clips;
  public:
    Animation(const cgltf_data &,const Map &,const std::vector<AnimationSource> &);
    const std::vector<Clip> &list() const {return clips;}
    std::vector<AnimatedBatch> sample(size_t clip,float seconds) const;
};
}

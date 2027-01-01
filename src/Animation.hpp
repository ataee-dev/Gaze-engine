#pragma once
#include "Map.hpp"
#include "Pose.hpp"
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
struct SkinVertex {
    glm::vec4 position{},normal{},tangent{},weights{};
    glm::uvec4 indices{};
};
struct AnimatedBatch {
    std::shared_ptr<const std::vector<SkinVertex>> skin;
    std::vector<glm::mat4> palette;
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
    std::vector<std::string> names;
  public:
    Animation(const cgltf_data &,const Map &,const std::vector<AnimationSource> &);
    const std::vector<Clip> &list() const {return clips;}
    const auto &nodes() const { return names; }
    int parent(int node) const;
    size_t morphCount() const;
    std::vector<AnimatedBatch> sample(size_t clip,float seconds,const PoseControls &controls={},
                                      float layerSeconds=0,std::vector<glm::mat4> *skeleton=nullptr) const;
};
}

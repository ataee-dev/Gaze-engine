#pragma once
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <vector>

namespace gaze::physics {
using V = glm::vec3;
using Id = uint32_t;
enum class Shape { Box, Sphere, Cylinder, Capsule, Hull, Triangles, Compound, Heightfield };
enum class Motion { Static, Dynamic, Kinematic };
struct Material {
    float friction, restitution;
};
inline constexpr Material wood{.58f, .26f}, steel{.4f, .12f}, rubber{.9f, .72f}, glass{.32f, .13f},
    concrete{.72f, .06f}, soil{.85f, .02f}, ice{.04f, .05f};
struct Pose {
    V position{};
    glm::quat rotation{1, 0, 0, 0};
    glm::mat4 matrix() const;
};
struct Body {
    Pose pose{};
    V half{.5f};
    Motion motion = Motion::Dynamic;
    Shape shape = Shape::Box;
    Material material = wood;
    float mass = 10, damping = .05f;
    bool sensor = false, ccd = false;
    unsigned group = 0, mask = 255;
    std::vector<V> points;
    std::vector<float> heights;
};
enum class Joint { Point, Distance, Fixed, Hinge, Slider, SixDOF };
struct Contact {
    enum Phase { Enter, Stay, Exit } phase;
    Id a, b;
    float speed;
};
class World {
    struct Impl;
    std::unique_ptr<Impl> core;

  public:
    explicit World(unsigned workers = 2);
    ~World();
    Id add(const Body &);
    void remove(Id);
    Pose pose(Id) const;
    void move(Id, Pose, float dt);
    V velocity(Id) const;
    void velocity(Id, V);
    void impulse(Id, V);
    void force(Id, V);
    void torque(Id, V);
    void gravity(V);
    bool active(Id) const;
    void buoyancy(Id, float height, float lift, float dt);
    void springGrab(Id, V target, float stiffness, float damping, float limit);
    void join(Id, Id, Joint, V pointA, V pointB, float frequency = 0);
    Id ray(V origin, V delta, float &fraction) const;
    Id sweep(V origin, V delta, float radius, float &fraction) const;
    std::vector<Id> overlap(V center, float radius) const;
    void step(float dt = 1.f / 120, int substeps = 1);
    const std::vector<Contact> &contacts() const;
    void optimize();
};
} // namespace gaze::physics

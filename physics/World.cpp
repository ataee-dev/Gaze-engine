#include "World.hpp"

// Jolt feature selection must precede all other Jolt includes.
#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceMask.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterMask.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>
#include <algorithm>
#include <mutex>
#include <stdexcept>
namespace gaze::physics {
namespace J = JPH;
namespace {
struct Library {
    Library() {
        J::RegisterDefaultAllocator();
        J::Factory::sInstance = new J::Factory;
        J::RegisterTypes();
    }
    ~Library() {
        J::UnregisterTypes();
        delete J::Factory::sInstance;
        J::Factory::sInstance = nullptr;
    }
};
J::Vec3 j(V v) { return {v.x, v.y, v.z}; }
V g(J::Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
J::Quat j(glm::quat q) { return {q.x, q.y, q.z, q.w}; }
Id id(J::BodyID b) { return b.GetIndexAndSequenceNumber(); }
J::ShapeRefC makeShape(const Body &b) {
    auto build = [](const J::ShapeSettings &s) -> J::ShapeRefC {
        auto r = s.Create();
        if (!r.IsValid())
            throw std::invalid_argument(r.GetError().c_str());
        return r.Get();
    };
    auto h = b.half;
    float edge = std::min({h.x, h.y, h.z, .05f}) * .35f;
    switch (b.shape) {
    case Shape::Box:
        return new J::BoxShape(j(h), edge);
    case Shape::Sphere:
        return new J::SphereShape(h.x);
    case Shape::Cylinder:
        return new J::CylinderShape(h.y, h.x, edge);
    case Shape::Capsule:
        return new J::CapsuleShape(h.y, h.x);
    case Shape::Hull: {
        J::Array<J::Vec3> pts;
        for (auto p : b.points)
            pts.push_back(j(p));
        return build(J::ConvexHullShapeSettings(pts));
    }
    case Shape::Compound: {
        J::StaticCompoundShapeSettings s;
        for (auto p : b.points)
            s.AddShape(j(p), J::Quat::sIdentity(), new J::BoxShape(j(h), edge));
        return build(s);
    }
    case Shape::Triangles: {
        if (b.motion != Motion::Static || b.points.empty() || b.points.size() % 3)
            throw std::invalid_argument("Static triangle triples required");
        J::TriangleList list;
        for (size_t i = 0; i < b.points.size(); i += 3)
            list.emplace_back(j(b.points[i]), j(b.points[i + 1]), j(b.points[i + 2]));
        return build(J::MeshShapeSettings(list));
    }
    case Shape::Heightfield: {
        unsigned n = unsigned(std::sqrt(b.heights.size()));
        if (b.motion != Motion::Static || n < 8 || size_t(n) * n != b.heights.size())
            throw std::invalid_argument("Static square heightfield required");
        return build(J::HeightFieldShapeSettings(b.heights.data(), J::Vec3::sZero(), j(h), n));
    }
    }
    throw std::invalid_argument("Invalid collider");
}
} // namespace
struct World::Impl final : J::ContactListener {
    J::BroadPhaseLayerInterfaceMask layers{2};
    J::ObjectVsBroadPhaseLayerFilterMask vs{layers};
    J::ObjectLayerPairFilterMask pairs;
    J::TempAllocatorImpl temp{32u << 20};
    J::JobSystemThreadPool jobs;
    std::vector<Contact> events;
    std::mutex guard;
    struct Link {
        Id a, b;
        J::Ref<J::TwoBodyConstraint> constraint;
    };
    std::vector<Link> links;
    J::PhysicsSystem sys;
    J::BodyInterface &bodies = sys.GetBodyInterface();
    Impl(unsigned workers) : jobs(J::cMaxPhysicsJobs, J::cMaxPhysicsBarriers, std::min(workers, 16u)) {
        layers.ConfigureLayer(J::BroadPhaseLayer(0), 1, 0);
        sys.Init(32768, 0, 65536, 32768, layers, vs, pairs);
        sys.SetContactListener(this);
    }
    ~Impl() {
        sys.SetContactListener(nullptr);
        for (auto &l : links)
            sys.RemoveConstraint(l.constraint);
    }
    void record(Contact::Phase phase, const J::Body &a, const J::Body &b, const J::ContactManifold &m) {
        float speed = std::max(0.f, (a.GetLinearVelocity() - b.GetLinearVelocity()).Dot(m.mWorldSpaceNormal));
        std::lock_guard lock(guard);
        events.push_back({phase, id(a.GetID()), id(b.GetID()), speed});
    }
    void OnContactAdded(const J::Body &a, const J::Body &b, const J::ContactManifold &m,
                        J::ContactSettings &) override {
        record(Contact::Enter, a, b, m);
    }
    void OnContactPersisted(const J::Body &a, const J::Body &b, const J::ContactManifold &m,
                            J::ContactSettings &) override {
        record(Contact::Stay, a, b, m);
    }
    void OnContactRemoved(const J::SubShapeIDPair &p) override {
        std::lock_guard lock(guard);
        events.push_back({Contact::Exit, id(p.GetBody1ID()), id(p.GetBody2ID()), 0});
    }
};
World::World(unsigned workers) {
    static Library library;
    core = std::make_unique<Impl>(workers);
}
World::~World() = default;
glm::mat4 Pose::matrix() const { return glm::translate(glm::mat4(1), position) * glm::mat4_cast(rotation); }
Id World::add(const Body &b) {
    if (!glm::all(glm::greaterThan(b.half, V(0))) || !(b.mass > 0) || b.group > 255 || b.mask > 255)
        throw std::invalid_argument("Invalid dimensions, mass or filter");
    bool fixed = b.motion == Motion::Static;
    auto layer = J::ObjectLayerPairFilterMask::sGetObjectLayer(b.group ? b.group
                                                               : fixed ? 1
                                                                       : 2,
                                                               fixed && !b.group ? b.mask & 254 : b.mask);
    auto type = fixed                         ? J::EMotionType::Static
                : b.motion == Motion::Dynamic ? J::EMotionType::Dynamic
                                              : J::EMotionType::Kinematic;
    J::BodyCreationSettings s(makeShape(b), j(b.pose.position), j(glm::normalize(b.pose.rotation)), type,
                              layer);
    s.mIsSensor = b.sensor;
    s.mFriction = b.material.friction;
    s.mRestitution = b.material.restitution;
    s.mLinearDamping = s.mAngularDamping = b.damping;
    if (!fixed) {
        s.mOverrideMassProperties = J::EOverrideMassProperties::CalculateInertia;
        s.mMassPropertiesOverride.mMass = b.mass;
        if (b.ccd && !b.sensor)
            s.mMotionQuality = J::EMotionQuality::LinearCast;
    }
    auto result =
        core->bodies.CreateAndAddBody(s, fixed ? J::EActivation::DontActivate : J::EActivation::Activate);
    if (result.IsInvalid())
        throw std::runtime_error("Physics capacity exceeded");
    return id(result);
}
void World::remove(Id x) {
    std::erase_if(core->links, [&](auto &l) {
        if (x != l.a && x != l.b)
            return false;
        core->sys.RemoveConstraint(l.constraint);
        return true;
    });
    core->bodies.RemoveBody(J::BodyID(x));
    core->bodies.DestroyBody(J::BodyID(x));
}
Pose World::pose(Id x) const {
    J::RVec3 p;
    J::Quat q;
    core->bodies.GetPositionAndRotation(J::BodyID(x), p, q);
    return {g(p), {q.GetW(), q.GetX(), q.GetY(), q.GetZ()}};
}
void World::move(Id x, Pose p, float dt) {
    core->bodies.MoveKinematic(J::BodyID(x), j(p.position), j(p.rotation), dt);
}
V World::velocity(Id x) const { return g(core->bodies.GetLinearVelocity(J::BodyID(x))); }
void World::velocity(Id x, V v) { core->bodies.SetLinearVelocity(J::BodyID(x), j(v)); }
void World::impulse(Id x, V v) { core->bodies.AddImpulse(J::BodyID(x), j(v)); }
void World::force(Id x, V v) { core->bodies.AddForce(J::BodyID(x), j(v)); }
void World::torque(Id x, V v) { core->bodies.AddTorque(J::BodyID(x), j(v)); }
void World::gravity(V v) { core->sys.SetGravity(j(v)); }
bool World::active(Id x) const { return core->bodies.IsActive(J::BodyID(x)); }
void World::buoyancy(Id x, float y, float lift, float dt) {
    core->bodies.ApplyBuoyancyImpulse(J::BodyID(x), {0, y, 0}, J::Vec3::sAxisY(), lift, .8f, .4f,
                                      J::Vec3::sZero(), core->sys.GetGravity(), dt);
}
void World::springGrab(Id x, V target, float k, float damp, float limit) {
    V f = (target - pose(x).position) * k - velocity(x) * damp;
    force(x, f * std::min(1.f, limit / std::max(.001f, glm::length(f))));
}
void World::join(Id a, Id b, Joint kind, V p, V q, float hz) {
    auto attach = [&](auto &s) {
        auto *c = core->bodies.CreateConstraint(&s, J::BodyID(a), J::BodyID(b));
        core->links.push_back({a, b, c});
        core->sys.AddConstraint(c);
    };
    auto connect = [&](auto &&s) {
        s.mPoint1 = j(p);
        s.mPoint2 = j(q);
        attach(s);
    };
    switch (kind) {
    case Joint::Point:
        connect(J::PointConstraintSettings{});
        break;
    case Joint::Fixed: {
        J::FixedConstraintSettings s;
        s.mAutoDetectPoint = false;
        connect(s);
        break;
    }
    case Joint::Hinge:
        connect(J::HingeConstraintSettings{});
        break;
    case Joint::Slider: {
        J::SliderConstraintSettings s;
        s.mAutoDetectPoint = false;
        connect(s);
        break;
    }
    case Joint::Distance: {
        J::DistanceConstraintSettings s;
        s.mLimitsSpringSettings.mFrequency = hz;
        s.mLimitsSpringSettings.mDamping = .7f;
        connect(s);
        break;
    }
    case Joint::SixDOF: {
        J::SixDOFConstraintSettings s;
        s.mPosition1 = j(p);
        s.mPosition2 = j(q);
        for (int i = 0; i < 6; i++)
            s.SetLimitedAxis(J::SixDOFConstraintSettings::EAxis(i), i < 3 ? -.1f : -.5f, i < 3 ? .1f : .5f);
        attach(s);
        break;
    }
    }
}
Id World::ray(V origin, V delta, float &fraction) const {
    J::RayCastResult hit;
    core->sys.GetNarrowPhaseQuery().CastRay({j(origin), j(delta)}, hit);
    fraction = hit.mFraction;
    return id(hit.mBodyID);
}
Id World::sweep(V origin, V delta, float radius, float &fraction) const {
    J::SphereShape sphere(radius);
    sphere.SetEmbedded();
    J::ClosestHitCollisionCollector<J::CastShapeCollector> hit;
    core->sys.GetNarrowPhaseQuery().CastShape(
        J::RShapeCast(&sphere, J::Vec3::sReplicate(1), J::RMat44::sTranslation(j(origin)), j(delta)), {},
        J::RVec3::sZero(), hit);
    fraction = hit.HadHit() ? hit.mHit.mFraction : 1;
    return hit.HadHit() ? id(hit.mHit.mBodyID2) : ~Id(0);
}
std::vector<Id> World::overlap(V center, float radius) const {
    J::SphereShape sphere(radius);
    sphere.SetEmbedded();
    J::AllHitCollisionCollector<J::CollideShapeCollector> hits;
    core->sys.GetNarrowPhaseQuery().CollideShape(
        &sphere, J::Vec3::sReplicate(1), J::RMat44::sTranslation(j(center)), {}, J::RVec3::sZero(), hits);
    std::vector<Id> result;
    for (auto &h : hits.mHits)
        result.push_back(id(h.mBodyID2));
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}
void World::step(float dt, int substeps) {
    if (!(dt > 0) || substeps < 1)
        throw std::invalid_argument("Invalid physics step");
    core->events.clear();
    if (core->sys.Update(dt, substeps, &core->temp, &core->jobs) != J::EPhysicsUpdateError::None)
        throw std::runtime_error("Physics update capacity exceeded");
}
const std::vector<Contact> &World::contacts() const { return core->events; }
void World::optimize() { core->sys.OptimizeBroadPhase(); }
} // namespace gaze::physics

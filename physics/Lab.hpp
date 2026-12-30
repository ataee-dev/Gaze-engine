#pragma once
#include "Display.hpp"
#include "World.hpp"
#include <unordered_set>
namespace ph = gaze::physics;
using ph::Id;
constexpr Id none = ~Id(0);
constexpr float dt = 1.f / 120;
enum Part {
    Crate,
    Grille,
    Side,
    Lid,
    Load,
    Shot,
    Bay,
    Warm,
    Strip,
    Link,
    Washer,
    Fridge,
    Tire,
    Drum,
    Salvage
};
struct Item {
    Id body;
    Part part;
    vec3 scale;
    ph::Pose before;
    vec3 tint;
};
struct Lab {
    ph::World world;
    std::vector<Item> items;
    std::vector<Placement> scenery;
    int broken = 0;
    Id held = none;
    float reach = 0;
    Id spawn(Part part, vec3 p, vec3 half, float kg, quat q = {1, 0, 0, 0}, vec3 tint = vec3(1)) {
        ph::Body b;
        b.half = half;
        b.pose = {p, q};
        b.mass = kg;
        if (part == Shot) {
            b.shape = ph::Shape::Sphere;
            b.ccd = true;
        }
        if (part != Load)
            b.material = ph::steel;
        if (part == Drum || part == Tire)
            b.shape = ph::Shape::Cylinder;
        if (part == Tire)
            b.material = ph::rubber;
        Id x = world.add(b);
        items.push_back({x, part, part == Shot ? half : part == Link ? 2.f * half : vec3(1), b.pose, tint});
        return x;
    }
    void wall(vec3 p, vec3 half) {
        ph::Body b;
        b.motion = ph::Motion::Static;
        b.pose.position = p;
        b.half = half;
        b.material = ph::concrete;
        world.add(b);
    }
    void yard() {
        for (int i : {0, 1, 2, 3, 7, 8, 9})
            scenery.push_back({Salvage + i, false, mat4(1), {1, 1, 1, 0}});
        wall({0, .3, 0}, {22, .2, 22});
        wall({0, 3.55, -9}, {13, 3, .48});
        for (float s : {-1.f, 1.f})
            wall({s * 6.4f, 1.67f, .4f}, {1.58, 1.165, 6.73});
        for (vec4 car :
             {vec4(-.56, 1.16, .38, .77), vec4(-1.22, 1.16, -4.3, 1.24), vec4(-1.22, 2.52, -4.3, 1.41)}) {
            ph::Body b;
            b.motion = ph::Motion::Static;
            b.pose = {vec3(car), angleAxis(car.w, vec3(0, 1, 0))};
            b.half = {.94, .63, 2.19};
            world.add(b);
        }
        for (int i = 0; i < 4; i++) {
            float x = 1.44f + i * .78f;
            spawn(Washer, {x, 1.015, -3.56}, {.37, .51, .40}, 62);
            spawn(Fridge, {x, 1.425, -5}, {.37, .92, .424}, 48);
        }
        for (int i = 0; i < 5; i++)
            for (int k = 0; k < 2 + i % 4; k++)
                spawn(Tire, {3.14f + i * .34f, .635f + k * .264f, 2.4f - i * .96f}, {.44, .13, .44}, 9);
        for (int i = 0; i < 11; i++)
            spawn(Drum, {-3.8f + .43f * (i % 2), .99f, i * .72f - 4.35f}, {.339, .485, .339}, 16,
                  quat(1, 0, 0, 0), i % 2 ? vec3(1) : vec3(.39, .55, .72));
        for (int i = 0; i < 3; i++)
            spawn(Crate, {1.44f, .846f + .684f * i, .7f}, {.5, .34, .38}, 18);
        world.optimize();
    }
    explicit Lab(bool salvage) {
        if (salvage) {
            yard();
            return;
        }
        wall({0, -.2, 0}, {18, .2, 18});
        wall({0, 4, -9}, {15, 6, .25});
        scenery.push_back({Bay, true, mat4(1), vec4(1, 1, 1, 0)});
        for (float s : {-1.f, 1.f}) {
            wall({s * 8, 3, 0}, {.48, 3, 9});
            for (float z : {-6.f, -2.f, 2.f}) {
                scenery.push_back({Warm, true, translate(mat4(1), {s * 4.55, 1.35, z}), {1, 1, 1, 0}});
                scenery.push_back({Strip, true, translate(mat4(1), {s * 1.65, 4.6, z}), {1, 1, 1, 0}});
            }
        }
        for (int y = 0; y < 5; ++y)
            for (int x = 0; x < 6 - y / 2; ++x)
                spawn(Crate, {(x - 2.5f + .5f * (y / 2)) * 1.012f, .342f + .682f * y, 0}, {.5, .34, .38}, 18,
                      quat(1, 0, 0, 0), (x + 3 * y) % 4 == 0 ? vec3(.69, .85, .98) : vec3(1));
        ph::Body a;
        a.motion = ph::Motion::Static;
        a.half = vec3(.07f);
        a.pose.position = {-3.55, 5, -1.7};
        Id last = world.add(a);
        for (int i = 1; i <= 12; ++i) {
            bool ball = i == 12;
            vec3 pos = a.pose.position - vec3(0, i * .245f + (ball ? .17f : 0), 0);
            Id x =
                spawn(ball ? Shot : Link, pos, ball ? vec3(.29f) : vec3(.038, .121, .038), ball ? 42.f : 1.f);
            vec3 pivot = pos + vec3(0, ball ? .292 : .1225, 0);
            world.join(last, x, ph::Joint::Point, pivot, pivot);
            last = x;
        }
        world.impulse(last, {98, 0, 28});
        world.optimize();
    }
    void fire(vec3 eye, vec3 dir) {
        if (held != none) {
            world.impulse(held, dir * 90.f);
            held = none;
            return;
        }
        if (items.size() > 1700)
            return;
        Id x = spawn(Shot, eye + dir * .52f, vec3(.245f), 53);
        world.velocity(x, dir * 26.f);
    }
    void grab(vec3 eye, vec3 dir) {
        float f;
        auto hit = world.ray(eye, dir * 12.f, f);
        for (auto &i : items)
            if (i.body == hit) {
                held = hit;
                reach = std::max(1.3f, f * 12.f);
                break;
            }
    }
    void fracture(ph::Pose pose, vec3 v, vec3 tint) {
        ++broken;
        auto part = [&](Part kind, vec3 offset, vec3 h, float mass, float yaw = 0) {
            vec3 r = pose.rotation * offset;
            auto x =
                spawn(kind, pose.position + r, h, mass, pose.rotation * angleAxis(yaw, vec3(0, 1, 0)), tint);
            world.velocity(x, v + 2.6f * r);
        };
        for (float s : {-1.f, 1.f}) {
            part(Grille, {0, 0, s * .36f}, {.5, .294, .018}, 1.2f);
            part(Side, {s * .48f, 0, 0}, {.335, .294, .018}, .9f, half_pi<float>());
            part(Lid, {0, s * .317f, 0}, {.5, .022, .38}, 1.5f);
        }
        for (int x = 0; x < 4; ++x)
            for (int y = 0; y < 3; ++y)
                for (int z = 0; z < 3; ++z)
                    part(Load, {(x - 1.5f) * .22f, (y - 1) * .178f, (z - 1) * .211f}, {.102, .085, .101},
                         .3f);
    }
    void tick(vec3 eye, vec3 dir) {
        if (held != none)
            world.springGrab(held, eye + dir * reach, 1100, 160, 1400);
        for (auto &i : items)
            i.before = world.pose(i.body);
        world.step();
        std::unordered_set<Id> impacts;
        for (auto &e : world.contacts())
            if (e.phase == ph::Contact::Enter && e.speed > 6.f) {
                impacts.insert(e.a);
                impacts.insert(e.b);
            }
        for (size_t n = items.size(); n-- > 0;) {
            auto i = items[n];
            auto p = world.pose(i.body);
            bool smash = i.part == Crate && impacts.contains(i.body);
            if (smash || p.position.y < -15) {
                auto velocity = world.velocity(i.body);
                if (held == i.body)
                    held = none;
                world.remove(i.body);
                items.erase(items.begin() + n);
                if (smash)
                    fracture(p, velocity, i.tint);
            }
        }
    }
    void sync(Renderer &r, float t) {
        auto list = scenery;
        for (auto &i : items) {
            auto p = world.pose(i.body);
            p.position = mix(i.before.position, p.position, t);
            p.rotation = slerp(i.before.rotation, p.rotation, t);
            list.push_back({i.part, true, scale(p.matrix(), i.scale), vec4(i.tint, 0)});
        }
        r.sync(list);
    }
};

#include "World.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
using namespace gaze::physics;
void check(bool value, const char *msg) {
    if (!value)
        throw std::runtime_error(msg);
}
void stackTrial(std::vector<double>& times,int& minimum) {
    World w;
    Body b;
    b.motion = Motion::Static;
    b.half = {.5, .1, .5};
    for (int i = 0; i < 10000; i++) {
        b.pose.position = {i % 100 - 50.f, -.1f, i / 100 - 50.f};
        w.add(b);
    }
    b.motion = Motion::Dynamic;
    b.half = V(.25f);
    std::vector<Id> ids;
    for (int i = 0; i < 1000; i++) {
        b.pose.position = {i % 10 - 5.f, .26f + .52f * (i / 100), (i / 10) % 10 - 5.f};
        ids.push_back(w.add(b));
    }
    w.optimize();
    for (int n = 0; n < 10; n++)
        w.step();
    for (int n = 0; n < 40; n++) {
        auto start = std::chrono::steady_clock::now();
        w.step();
        times.push_back(
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        int active = 0;
        for (auto id : ids)
            active += w.active(id);
        minimum = std::min(minimum, active);
    }
}
void benchmark() {
    // Fresh stacks keep the measurement shorter than the idle-to-sleep interval.
    std::vector<double> times;
    int minimum = 1000;
    for(int trial=0;trial<3;trial++) stackTrial(times,minimum);
    check(minimum==1000,"a measured stack went to sleep");
    std::sort(times.begin(), times.end());
    std::cout << "10000 static tiles + 1000 dynamic boxes, minimum active " << minimum
              << ", 3 x 40 ticks at 1/120 s, 2 workers, median " << times[60] << " ms, p95 " << times[113]
              << " ms\n";
}
int main(int argc, char **) try {
    if (argc > 1) {
        benchmark();
        return 0;
    }
    World w;
    Body floor;
    floor.motion = Motion::Static;
    floor.half = {10, .1, 10};
    floor.pose.position.y = -.1f;
    auto base = w.add(floor);
    Body b;
    b.pose.position.y = 3;
    b.ccd = true;
    auto a = w.add(b);
    float fraction = 0;
    check(w.ray({0, 6, 0}, {0, -10, 0}, fraction) == a && std::abs(fraction - .25f) < .001f, "ray");
    check(w.sweep({0, 6, 0}, {0, -10, 0}, .2f, fraction) == a && fraction < .25f, "sweep");
    check(w.overlap({0, 3, 0}, .6f).size() == 1, "overlap");
    bool enter = false, stay = false, exit = false;
    for (int i = 0; i < 360; i++) {
        w.step();
        for (auto &c : w.contacts()) {
            enter |= c.phase == Contact::Enter && c.speed > 4;
            stay |= c.phase == Contact::Stay;
        }
    }
    check(enter && stay && std::abs(w.pose(a).position.y - .5f) < .02f && !w.active(a), "sleeping contact");
    w.impulse(a, {0, 110, 0});
    for (int i = 0; i < 6; i++) {
        w.step();
        for (auto &c : w.contacts())
            exit |= c.phase == Contact::Exit;
    }
    check(w.active(a) && exit, "wake and exit");
    w.remove(a);
    b.half = V(.08f);
    b.shape = Shape::Sphere;
    b.pose.position.y = .9f;
    a = w.add(b);
    w.velocity(a, {0, -200, 0});
    w.step();
    check(w.pose(a).position.y > 0, "ccd");
    w.remove(a);
    b.sensor = true;
    a = w.add(b);
    w.velocity(a, {0, -5, 0});
    bool sensor = false;
    for (int i = 0; i < 40; i++) {
        w.step();
        sensor |= !w.contacts().empty();
    }
    check(sensor && w.pose(a).position.y < 0, "sensor");
    w.remove(a);
    b.sensor = false;
    b.mask = 0;
    a = w.add(b);
    for (int i = 0; i < 80; i++)
        w.step();
    check(w.pose(a).position.y < 0, "layer mask");
    w.remove(a);
    b.mask = 255;
    b.ccd = false;
    for (auto type : {Shape::Capsule, Shape::Cylinder, Shape::Hull, Shape::Compound, Shape::Triangles,
                      Shape::Heightfield}) {
        b.shape = type;
        b.points = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        if (type == Shape::Triangles) {
            b.motion = Motion::Static;
            b.points.pop_back();
        }
        b.heights.resize(64);
        auto id = w.add(b);
        w.step();
        w.remove(id);
    }
    b = Body{};
    b.pose.position.y = 3;
    for (auto kind :
         {Joint::Distance, Joint::Point, Joint::Hinge, Joint::Slider, Joint::Fixed, Joint::SixDOF}) {
        auto id = w.add(b);
        w.join(base, id, kind, {0, 4, 0}, {0, 4, 0});
        w.step();
        w.remove(id);
    }
    auto id = w.add(b);
    w.join(base, id, Joint::Distance, {0, 5, 0}, {0, 3, 0}, 5);
    for (int i = 0; i < 120; i++)
        w.step();
    check(std::abs(w.pose(id).position.y - 3) < .1f, "spring");
    w.remove(id);
    b.motion = Motion::Kinematic;
    id = w.add(b);
    w.move(id, {{3, 3, 0}}, .1f);
    for (int i = 0; i < 12; i++)
        w.step();
    check(std::abs(w.pose(id).position.x - 3) < .001f, "kinematic target");
    std::cout << "Physics passed\n";
    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}

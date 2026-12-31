#pragma once
#include "Atmosphere.hpp"
#include <vector>
#include <array>
#include <random>
#include <filesystem>
namespace pass {
using V = glm::vec3;
constexpr float tick = 1.f / 120;
struct Point {
    V p, f, right;
};
struct Track {
    std::vector<V> points;
    std::vector<float> marks;
    float length;
    explicit Track(std::filesystem::path file);
    Point sample(float s) const;
    float bend(float s) const;
};
struct Water {
    static constexpr int N = Atmosphere::grid;
    std::array<float, N * N> height{}, previous{}, temp{};
    void pulse(int x, int y, float power);
    void step();
};
enum Climate { Sun, Rain, Snow, Fog };
struct Weather {
    Climate target = Sun;
    float hour = 17.25f, rain = 0, snow = 0, mist = 0, wet = 0, cover = 0;
    bool cycle = false;
    void preset(Climate);
    void update(float dt);
    V sun() const;
    float grip() const;
};
struct Input {
    float gas = 0, brake = 0, turn = 0;
    bool hand = false;
};
struct Car {
    float speed = 0, along = 0, offset = 1.88f, heading = 0, steer = 0, spin = 0, roll = 0, pitch = 0;
    float throttle = 0, yaw = 0, slip = 0, brake = 0, impact = 0;
    void step(const Track &, Input, const Weather &);
    glm::mat4 pose(const Track &) const;
};
struct Particle {
    V p, v;
    float age, life, type;
};
struct Race {
    const Track &route;
    Car car;
    Weather weather;
    Water water;
    float time = 0, clock = 0, penalty = 0;
    int sector = 0, counter = 0;
    bool racing = false, finished = false;
    std::mt19937 rand{442};
    std::array<float, 8> splits{};
    std::array<float, Atmosphere::bins * 2> tracks{};
    std::vector<Particle> effects;
    std::vector<glm::vec4> vertices;
    explicit Race(const Track &track) : route(track) {}
    void step(Input);
    void recover();
    void restart();
    Atmosphere frame();
    Input assist() const;
    float uniform(float a, float b);
};
} // namespace pass

#include "Simulation.hpp"
#include <fstream>
#include <algorithm>
#include <stdexcept>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
namespace pass {
using namespace glm;
Track::Track(std::filesystem::path file) {
    std::ifstream in(file);
    V p;
    float s = 0;
    while (in >> p.x >> p.y >> p.z) {
        if (!points.empty()) {
            float ds = distance(p, points.back());
            if (!(ds > .01f && ds < 20))
                throw std::runtime_error("Invalid track interval");
            s += ds;
        }
        marks.push_back(s);
        points.push_back(p);
    }
    if (!in.eof() || points.size() < 16 ||
        !(distance(points.back(), points.front()) > .01f && distance(points.back(), points.front()) < 20))
        throw std::runtime_error("Missing or broken circuit");
    length = s + distance(points.back(), points.front());
    marks.push_back(length);
}
Point Track::sample(float s) const {
    s = mod(s, length);
    int n = int(points.size()),
        i = std::clamp(int(std::upper_bound(marks.begin(), marks.end(), s) - marks.begin()) - 1, 0, n - 1);
    float t = (s - marks[i]) / (marks[i + 1] - marks[i]);
    auto at = [&](int k) { return points[(k + n) % n]; };
    V f = normalize(mix(normalize(at(i + 1) - at(i - 1)), normalize(at(i + 2) - at(i)), t));
    return {mix(at(i), at(i + 1), t), f, normalize(cross(f, V(0, 1, 0)))};
}
float Track::bend(float s) const {
    return dot(sample(s + 2).f, sample(s - 2).right) * .25f;
}
void Water::pulse(int x, int z, float power) {
    height[(z & (N - 1)) * N + (x & (N - 1))] += power;
}
void Water::step() {
    // Damped finite-difference wave equation, squared Courant number 0.19 < 0.5.
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++) {
            int i = z * N + x;
            float lap = height[z * N + ((x + 1) & (N - 1))] + height[z * N + ((x - 1) & (N - 1))] +
                        height[(i + N) & (N * N - 1)] + height[(i - N) & (N * N - 1)] - 4 * height[i];
            temp[i] = .996f * (height[i] + .969f * (height[i] - previous[i]) + .19f * lap);
        }
    previous.swap(height);
    height.swap(temp);
}
void Weather::preset(Climate v) {
    target = v;
    rain = v == Rain;
    snow = v == Snow;
    mist = v == Fog;
    wet = rain;
    cover = snow;
}
void Weather::update(float dt) {
    float a = 1 - std::exp(-dt * .68f);
    rain = mix(rain, float(target == Rain), a);
    snow = mix(snow, float(target == Snow), a);
    mist = mix(mist, float(target == Fog), a);
    wet = clamp(wet + dt * (.24f * rain - .037f * (1 - rain) + .025f * cover * (1 - snow)), 0.f, 1.f);
    cover = clamp(cover + dt * (.11f * snow - .024f * (1 - snow) - .11f * rain), 0.f, 1.f);
    if (cycle)
        hour = mod(hour + dt * .12f, 24.f);
}
V Weather::sun() const {
    return sunAt(hour);
}
float Weather::grip() const {
    return clamp(1.f - wet * .26f - cover * .53f, .37f, 1.f);
}
void Car::step(const Track &tr, Input in, const Weather &w) {
    // Bicycle model in track coordinates. Lateral load and braking share a friction budget.
    float mu = w.grip() * (std::abs(offset) > 4.1f ? .65f : 1.f);
    float limit = mu * 10.8f;
    float maxSteer = .045f + .49f / (1 + speed * speed * .006f);
    steer = mix(steer, clamp(in.turn, -1.f, 1.f) * maxSteer, 1 - std::exp(-9 * tick));
    float omega = speed * std::tan(steer) / 2.78f;
    float lateral = std::min(limit, std::abs(omega * speed));
    float longitudinal = std::sqrt(std::max(.08f, 1 - .75f * lateral * lateral / (limit * limit))) * limit;
    throttle = in.gas;
    brake = in.hand ? 1 : in.brake;
    float force = clamp(8.7f * in.gas - 14 * brake, -longitudinal, longitudinal);
    float drag = .0036f * speed * speed + .39f + (.0015f * speed * speed) * w.wet;
    float acceleration = force - drag - 9.81f * tr.sample(along).f.y;
    speed = clamp(speed + acceleration * tick, 0.f, 58.f);
    float desired = clamp(omega, -limit / std::max(speed, 1.f), limit / std::max(speed, 1.f));
    yaw = mix(yaw, desired * (in.hand ? 1.27f : 1.f), 1 - std::exp(-tick * 12.f * mu));
    float curve = tr.bend(along);
    float ds = speed * std::cos(heading) * tick / std::max(.5f, 1 - curve * offset);
    heading = clamp(heading + yaw * tick - curve * ds, -1.23f, 1.23f);
    along += ds;
    offset += speed * std::sin(heading) * tick;
    impact = std::max(0.f, impact - tick);
    float margin = 4.65f - std::abs(std::sin(heading)) * 1.28f;
    if (std::abs(offset) > margin) {
        float dir = offset > 0 ? 1.f : -1.f;
        offset = dir * (margin - .05f);
        if (heading * dir > 0) {
            impact = .36f;
            speed *= .75f * std::cos(heading);
            heading *= -.27f;
            yaw *= .2f;
        }
    }
    spin = mod(spin + (in.hand ? 0 : speed) * tick / .366f, two_pi<float>());
    slip = mix(slip, clamp((abs(omega) - abs(desired)) * 2 + float(in.hand) * speed * .2f, 0.f, 1.f), .13f);
    roll = mix(roll, clamp(yaw * speed * .0055f, -.062f, .062f), .08f);
    pitch = mix(pitch, clamp(acceleration * .003f, -.041f, .029f), .075f);
}
mat4 Car::pose(const Track &tr) const {
    auto s = tr.sample(along);
    V up = normalize(cross(s.right, s.f));
    V p = s.p + s.right * offset + V(0, .01f - .011f * abs(offset), 0);
    mat4 m(vec4(s.right, 0), vec4(up, 0), vec4(-s.f, 0), vec4(p, 1));
    return rotate(m, -heading, V(0, 1, 0));
}
void Race::restart() {
    car = {};
    time = penalty = 0;
    sector = 0;
    finished = racing = false;
    effects.clear();
    splits.fill(0);
    tracks.fill(0);
}
void Race::recover() {
    float s = car.along;
    car = {};
    car.along = s;
    car.offset = 0;
    if (racing && !finished)
        penalty += 2;
    effects.clear();
}
float Race::uniform(float a, float b) {
    return std::uniform_real_distribution<float>(a, b)(rand);
}
Input Race::assist() const {
    float bend = route.bend(car.along + 2.6f);
    float target = 28;
    for (int j = 0; j <= 42; j += 4) {
        float turn = abs(route.bend(car.along + j));
        target = std::min(target, std::sqrt(6.6f * weather.grip() / (turn + .001f) + 7.f * j));
    }
    float desired =
        bend * car.speed / (1 - car.offset * bend) - car.heading * 3.1f - (car.offset - 1.6f) * .145f;
    float maxSteer = .045f + .49f / (1 + car.speed * car.speed * .006f);
    float input = atan(desired * 2.78f / std::max(4.f, car.speed)) / maxSteer;
    return {clamp((target - car.speed) * .4f, 0.f, 1.f), clamp((car.speed - target) * .39f, 0.f, 1.f),
            clamp(input, -1.f, 1.f), false};
}
void Race::step(Input in) {
    clock += tick;
    weather.update(tick);
    if (in.gas > .01f && !finished)
        racing = true;
    if (racing && !finished) {
        float before = car.impact;
        time += tick;
        car.step(route, in, weather);
        if (before <= 0 && car.impact > 0)
            penalty += .65f;
        while (sector < 8 && car.along >= route.marks[route.points.size() * (sector + 1) / 8]) {
            splits[sector++] = time + penalty;
        }
        if (sector == 8) {
            finished = true;
            car.throttle = 0;
            car.speed = 0;
            car.along = route.length;
        }
    }
    auto m = car.pose(route);
    V pos(m[3]), side(m[0]), back(m[2]);
    int bin = int(car.along / route.length * Atmosphere::bins) % Atmosphere::bins;
    tracks[bin * 2] = car.offset;
    tracks[bin * 2 + 1] = 1;
    if ((counter++ % 2) == 0) {
        if (weather.rain > 0)
            for (int j = 0; j < 4; j++)
                if (uniform(0, 1) < weather.rain)
                    water.pulse(int(rand() % 128), int(rand() % 128), uniform(-.6f, -.2f));
        if (weather.wet > .05f && car.speed > 2) {
            for (float sign : {-1.f, 1.f}) {
                V hit = pos + side * .86f * sign + back * 1.39f;
                water.pulse(int(hit.x * 16), int(hit.z * 16), car.speed * .021f * weather.wet);
            }
        }
        water.step();
    }
    if (counter % 60 == 0)
        for (size_t i = 1; i < tracks.size(); i += 2)
            tracks[i] = std::max(0.f, tracks[i] - .012f - .018f * weather.snow);
    for (auto &a : effects) {
        a.age += tick;
        a.p += a.v * tick;
        a.v.y += (a.type > 1.5f ? -6.5f : .48f) * tick;
        a.v.x += tick * .48f;
        a.v *= 1 - tick * .62f;
    }
    std::erase_if(effects, [](auto &a) { return a.age >= a.life; });
    for (float sideSign : {-1.f, 1.f}) {
        if (uniform(0, 1) < .083f + car.slip * .5f) {
            effects.push_back({pos + back * 2.33f + V(0, .295, 0) + side * (sideSign * .64f),
                               back * uniform(.4f, 2.4f) + V(uniform(-.25, .25), .42f, 0), 0,
                               uniform(.65f, 1.8f), 1});
        }
        if (uniform(0, 1) < (weather.wet + weather.cover) * car.speed * .034f) {
            effects.push_back(
                {pos + back * 1.66f + side * (sideSign * .89f) + V(0, .09, 0),
                 back * uniform(1, 4) + V(0, uniform(1, 3.8), 0) + side * sideSign * uniform(.2, 2), 0,
                 uniform(.26, .69), 2});
        }
    }
}
Atmosphere Race::frame() {
    auto m = car.pose(route);
    vertices.clear();
    vertices.reserve(effects.size() * 2);
    for (auto &a : effects) {
        vertices.emplace_back(a.p, a.age / a.life);
        vertices.emplace_back(a.v, a.type);
    }
    return {weather.sun(), V(m[3]),       -V(m[2]),  weather.rain, weather.snow, weather.mist,
            weather.wet,   weather.cover, car.speed, car.slip,     car.brake,    car.along,
            route.length,  water.height,  tracks,    vertices};
}
} // namespace pass

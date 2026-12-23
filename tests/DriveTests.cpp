#include "Simulation.hpp"
#include <iostream>
using namespace pass;
void check(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
int main() try {
    Track t("assets/Vesper.track");
    check(t.length > 1500 && glm::distance(t.sample(0).p, t.sample(t.length).p) < .01f, "closed loop");
    Race r(t);
    r.water.pulse(64, 64, 1);
    r.water.step();
    check(r.water.height[64 * 128 + 65] > 0, "wave propagation");
    for (int i = 0; i < 600; i++)
        r.water.step();
    for (float h : r.water.height)
        check(std::abs(h) < .002f, "water damping");
    r.weather.target = Snow;
    for (int i = 0; i < 1800; i++)
        r.step({});
    check(r.weather.cover > .88f, "snow accumulation");
    r.weather.target = Rain;
    r.weather.hour = 23.9f;
    r.weather.cycle = true;
    for (int i = 0; i < 1500; ++i)
        r.step({});
    check(r.weather.hour < 2 && r.weather.sun().y < 0, "day cycle");
    check(r.weather.cover < .02f && r.weather.wet > .95f, "rain melts snow");
    r.weather.cycle = false;
    float last = 0;
    for (auto c : {Sun, Rain, Snow}) {
        Car car;
        car.speed = 17;
        r.weather.preset(c);
        while (car.speed > .001f && car.along < 150)
            car.step(t, {0, 1}, r.weather);
        std::cout << "Stopping distance " << car.along << " m\n";
        check(car.along > last, "tire grip");
        last = car.along;
        r.restart();
        for (int i = 0; i < 30000 && !r.finished; i++)
            r.step(r.assist());
        std::cout << "Lap " << r.sector << " sectors, " << r.time << " seconds, penalty " << r.penalty
                  << "\n";
        check(r.finished && r.sector == 8 && r.penalty == 0, "complete lap");
    }
    r.restart();
    for (int i = 0; i < 700; i++)
        r.step({1, 0, 1});
    check(r.penalty > 0 && std::abs(r.car.offset) < 4.7f, "guardrail impact");
    r.recover();
    check(r.car.speed == 0 && r.car.offset == 0, "reset");
    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}

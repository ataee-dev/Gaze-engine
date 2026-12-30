#include "World06.hpp"
#include <iostream>
using namespace gaze;
using namespace gaze::game;
void require(bool b) {
    if (!b)
        throw std::runtime_error("Game test failed");
}
template <class F> void reject(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    require(false);
}
int main(int argc, char **argv) try {
    if (argc != 2)
        return 2;
    fs::path root = argv[1];
    fs::create_directories(root);
    World world;
    world.define("HitPoints", [](auto &v) { return v.is_number_integer() && v >= 0; });
    world.define("Tag", [](auto &v) { return v.is_string(); });
    for (int i = 0; i < 1000; i++) {
        auto h = world.create();
        world.put(h, "HitPoints", i);
        world.put(h, "Tag", "actor");
        world.remove(h, "Tag");
        require(world.get(h).components.size() == 1);
    }
    auto first = world.entities().front();
    auto id = world.get(first).uuid;
    reject([&] { world.put(first, "HitPoints", "bad"); });
    reject([&] { world.put(first, "unregistered", 12); });
    auto p = Project::read("studio/projects/Aerofoil.gaze");
    auto data = world.snapshot();
    p.gameData = Json{{"entities", data}}.dump();
    p.save(root / "copy.gaze");
    world.load(Json::parse(Project::read(root / "copy.gaze").gameData).at("entities"));
    require(!world.valid(first) && world.valid(world.find(id)) && world.snapshot() == data);
    reject([&] { world.get(first); });
    std::cout << "C01 1000 entities reloaded in order, UUID lookup and stale handle checks passed\n";
    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}

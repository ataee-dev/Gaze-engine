#include "Display.hpp"
#include "Scene.hpp"
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
using namespace gaze;
static void replay(const Project &p, const fs::path &input, const fs::path &image) {
    auto spec = nlohmann::json::parse(readText(input));
    int count = spec.at("ticks"), w = spec.value("width", 480), h = spec.value("height", 270);
    unsigned seed = spec.at("seed");
    if (count < 1 || count > 100000 || w < 64 || h < 64 || w > 4096 || h > 4096)
        throw std::invalid_argument("Invalid replay bounds");
    std::map<int, std::vector<int>> keys;
    for (auto &k : spec.at("input")) {
        int at = k.at("tick");
        if (at < 0 || at >= count || keys.contains(at))
            throw std::invalid_argument("Invalid input tick");
        keys[at] = k.at("keys").get<std::vector<int>>();
    }
    std::vector<int> held;
    Runtime runtime;
    runtime.key = [&](int code) { return std::find(held.begin(), held.end(), code) != held.end(); };
    runtime.seed = seed;
    if (!runtime.compileProject(p))
        throw std::runtime_error(runtime.messages.back());
    Frame f;
    for (int tick = 0; tick < count; tick++) {
        if (keys.contains(tick))
            held = keys.at(tick);
        f = runtime.evaluate(p, float(tick) / 60);
        if (!runtime.healthy())
            throw std::runtime_error(runtime.messages.back());
    }
    for (auto &test : spec.at("assertions")) {
        int id = test.at("id");
        auto a = std::find_if(f.actors.begin(), f.actors.end(), [&](auto &a) { return a.id == id; });
        if (a == f.actors.end())
            throw std::runtime_error("Missing actor " + std::to_string(id));
        if (test.contains("x")) {
            float x = test.at("x");
            if (!(std::abs(a->transform.position.x - x) < .0001f))
                throw std::runtime_error("Actor X mismatch");
        }
        if (test.contains("enabled") && a->enabled != test.at("enabled").get<bool>())
            throw std::runtime_error("Visibility mismatch");
    }
    auto data = assemble(p);
    Display display;
    display.start(w, h, true);
    auto renderer = createOpenGL(data, {true, true, qualityIndex(spec.value("quality", "low"))});
    float time = float(count - 1) / 60;
    renderer->materials(f.materials);
    playClips(*renderer, data, f, time);
    renderer->sync(instances(f, time));
    auto stats = renderer->draw(f.camera, w, h, time);
    drawCanvas(*renderer,f,w,h);
    renderer->save(image);
    std::cout << "seed " << seed << " ticks " << count << " actors " << f.actors.size() << " draws "
              << stats.draws << " triangles " << stats.triangles << '\n';
}

int main(int argc, char **argv) try {
    if (argc < 3)
        throw std::invalid_argument(
            "gaze-cli check|migrate|bundle|replay PROJECT [OUT | linux|windows OUT | SPEC PNG]");
    auto p = Project::read(fs::absolute(argv[2]));
    std::string op = argv[1];
    Runtime session;
    if ((op == "check" || op == "bundle") && !session.compileProject(p))
        throw std::runtime_error(session.messages.back());
    if (op == "replay" && argc == 5) {
        replay(p, argv[3], argv[4]);
    } else if (op == "bundle" && argc == 5) {
        std::string platform = argv[3];
        if (platform != "windows" && platform != "linux")
            throw std::invalid_argument("Expected windows or linux");
        bundle(p, fs::absolute(argv[0]).parent_path(), fs::absolute(argv[4]), platform == "windows");
    } else if (op == "migrate" && argc == 4) {
        if (fs::exists(argv[3]))
            throw std::runtime_error("Choose a new project file");
        p.save(argv[3]);
        Project::read(argv[3]);
    } else if (op == "check" && argc == 3) {
        auto data = assemble(p);
        std::cout << data.batches.size() << " mesh batches\n";
    } else
        throw std::invalid_argument("Unknown command or invalid arguments");
    std::cout << p.title << " / " << p.actors.size() << " actors\n";
} catch (const std::exception &error) {
    std::cerr << "gaze-cli: " << error.what() << '\n';
    return 1;
}

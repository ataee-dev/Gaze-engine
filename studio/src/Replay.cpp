#include "Controls.hpp"
#include "Display.hpp"
#include "Scene.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
using namespace gaze;
void gaze::replay(const Project &p, const fs::path &input, const fs::path &image, bool persistence) {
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
    if (!runtime.compileProject(p, persistence))
        throw std::runtime_error(runtime.messages.back());
    auto data = assemble(p);
    Display display;
    display.start(w, h, true);
    auto renderer = createOpenGL(data, {true, true, qualityIndex(spec.value("quality", "low"))});
    int stride = spec.value("stride", 0);
    if (stride < 0 || (stride && count / stride > 1800))
        throw std::invalid_argument("Invalid clip length");
    auto folder = image.parent_path() / (image.stem().string() + "-frames");
    if (stride)
        fs::create_directories(folder);
    EffectsMixer mixer;
    std::ofstream track;
    if (spec.value("effects", false)) {
        auto path = image.parent_path() / (image.stem().string() + ".f32le");
        track.open(path, std::ios::binary | std::ios::trunc);
        if (!track)
            throw std::runtime_error("Cannot write effects track");
    }
    Frame f;
    Stats stats;
    auto start = std::chrono::steady_clock::now();
    auto render = [&](float time, const fs::path &path) {
        renderer->materials(f.materials);
        playClips(*renderer, data, f, time);
        renderer->sync(instances(f, time));
        if(spec.contains("quality"))f.camera.graphics.quality=qualityIndex(spec.at("quality").get<std::string>());
        stats = renderer->draw(f.camera, w, h, time);
        drawCanvas(*renderer, f, w, h);
        renderer->save(path);
        auto now = std::chrono::steady_clock::now();
        std::cout << "capture " << time << " cpu_ms " << stats.cpuMs << " gpu_ms " << stats.gpuMs
                  << " elapsed_ms " << std::chrono::duration<double, std::milli>(now - start).count()
                  << " particles " << stats.particles << " volumes " << stats.volumes << " draws " << stats.draws << " triangles " << stats.triangles << '\n';
        start = now;
    };
    for (int tick = 0; tick < count; tick++) {
        if (keys.contains(tick))
            held = keys.at(tick);
        f = runtime.evaluate(p, float(tick) / 60);
        if (track.is_open()) {
            float stereo[1600];
            mixer.submit(f);
            mixer.render(stereo, 800);
            track.write(reinterpret_cast<const char *>(stereo), sizeof(stereo));
            if (!track)
                throw std::runtime_error("Writing effects track failed");
        }
        if (stride && tick % stride == 0) {
            auto number = std::to_string(1000000 + tick / stride).substr(1);
            render(float(tick) / 60, folder / (number + ".png"));
        }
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
    for (auto &widget : f.canvas)
        if (!widget.text.empty())
            std::cout << "label " << widget.text << '\n';
    for (auto &line : runtime.messages)
        if (!line.starts_with("Signal "))
            std::cout << line << '\n';
    if (spec.contains("expectText")) {
        auto text = spec.at("expectText").get<std::string>();
        if (std::none_of(f.canvas.begin(), f.canvas.end(),
                         [&](auto &w) { return w.text.find(text) != std::string::npos; }))
            throw std::runtime_error("Missing HUD text: " + text);
    }
    render(float(count - 1) / 60, image);
    std::cout << "seed " << seed << " ticks " << count << " actors " << f.actors.size() << " draws "
              << stats.draws << " triangles " << stats.triangles << '\n';
}

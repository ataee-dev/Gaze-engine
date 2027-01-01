#include "Display.hpp"
#include "Editor.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
using namespace gaze;
void Export::begin(const Project &p, Runtime &rt, const fs::path &path, int width, int height, int frames,
                   float from, float to, float speed) {
    p.validate();
    if (width < 64 || width > 8192 || height < 64 || height > 8192 || frames < 1 || frames > 120 ||
        from < 0 || to > p.duration || !std::isfinite(speed) || speed < .1f || speed > 10 || !(to > from))
        throw std::runtime_error("Invalid export parameters");
    if (fs::exists(path) && (!fs::is_directory(path) || !fs::is_empty(path)))
        throw std::runtime_error("Choose a new or empty output folder");
    if (!rt.compileProject(p))
        throw std::runtime_error("Lua compile failed");
    fs::create_directories(path);
    directory = path;
    w = width;
    h = height;
    fps = frames;
    number = 0;
    rate = speed;
    start = from;
    total = std::max(1, int(std::ceil((to - from) * frames / speed - .00001f)));
    Project clip = p;
    clip.duration = (to - from) / speed;
    for (auto &q : clip.cues) {
        float end = std::min(q.time + q.duration, to);
        q.time = std::max(0.f, (q.time - from) / speed);
        q.duration = (end - from) / speed - q.time;
    }
    writeText(path / "captions.srt", clip.srt());
    writeText(path / "fps.txt", std::to_string(fps));
    running = true;
}
void Export::step(const Project &p, Runtime &rt, Renderer &renderer,const Map &map) {
    float t = start + number * rate / fps;
    auto frame = rt.evaluate(p, t);
    if (!rt.healthy())
        throw std::runtime_error(rt.messages.back());
    renderer.materials(frame.materials);
    playClips(renderer,map,frame,t);
    renderer.sync(instances(frame,t));
    rt.renderHooks(renderer,map,nullptr);
    auto stats=renderer.draw(frame.camera, w, h, t);
    rt.renderHooks(renderer,map,&stats);
    drawCanvas(renderer,frame,w,h);
    std::ostringstream name;
    name << "frame-" << std::setw(6) << std::setfill('0') << number << ".png";
    renderer.save(directory / name.str());
    if(stats.hdrOutput) {
        fs::create_directories(directory/"HDR");
        renderer.saveHDR(directory/"HDR"/name.str());
    }
    if (++number >= total) {
        running = false;
        rt.log("Sequence saved to " + directory.string());
    }
}
int main(int argc, char **argv) try {
    fs::path ui, out, file, save, script, map, plugin;
    int w = 1600, h = 960, fps = 0, page = 0;
    float from = -1, to = -1, speed = 1;
    Settings settings{true, true};
    fs::path build;
    bool empty=false,windows=false,sparks=false;
    std::vector<fs::path> imports;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        auto next = [&]() {
            if (++i >= argc)
                throw std::runtime_error("Missing argument for " + arg);
            return std::string(argv[i]);
        };
        if(arg=="--new")empty=true;
        else if(arg=="--import")imports.push_back(fs::absolute(next()));
        else if(arg=="--sparks")sparks=true;
        else if(arg=="--bundle"){auto os=next();if(os!="windows" && os!="linux")throw std::runtime_error("Expected windows or linux");windows=os=="windows";build=fs::absolute(next());}
        else if (arg == "--quality") settings.quality=qualityIndex(next());
        else if (arg == "--ui-shot")
            ui = fs::absolute(next());
        else if (arg == "--export")
            out = fs::absolute(next());
        else if (arg == "--project")
            file = fs::absolute(next());
        else if (arg == "--save-project")
            save = fs::absolute(next());
        else if (arg == "--plugin")
            plugin = fs::absolute(next());
        else if (arg == "--map")
            map = fs::absolute(next());
        else if (arg == "--script")
            script = fs::absolute(next());
        else if (arg == "--page") {
            std::string name = next();
            page = name=="profiler"?10:name=="curves"?9:name=="assets"?7:name=="vfx"?8:name == "lua"       ? 1
                   : name == "plugins" ? 2
                   : name == "export"  ? 3
                   : name == "project" ? 4
                   : name == "material"? 6
                   : name == "object"  ? 5
                   : name == "scene"   ? 0
                                       : -1;
            if (page < 0)
                throw std::runtime_error("Unknown page");
        } else if (arg == "--full")
            settings.balanced = false;
        else if (arg == "--size") {
            w = std::stoi(next());
            h = std::stoi(next());
        } else if (arg == "--fps")
            fps = std::stoi(next());
        else if (arg == "--from")
            from = std::stof(next());
        else if (arg == "--to")
            to = std::stof(next());
        else if (arg == "--speed")
            speed = std::stof(next());
        else
            throw std::runtime_error("Unknown argument " + arg);
    }
    if (out.empty() && (w < 1100 || h < 700))
        throw std::runtime_error("Editor requires at least 1100x700");
    if (!std::isfinite(from) || !std::isfinite(to) || w < 64 || h < 64 || w > 8192 || h > 8192)
        throw std::runtime_error("Invalid dimensions or time");
    auto exe = fs::absolute(argv[0]).parent_path();
    if (!fs::exists("assets/Solis.glb"))
        fs::current_path(exe);
    if(empty && !file.empty())throw std::runtime_error("Choose --new or --project");
    Project project=empty?Project::empty():file.empty()?Project::demo(Map(map.empty()?fs::path("assets/Solis.glb"):map)):Project::read(file);
    if(!map.empty()){project.blank=false;project.baseMap=map.string();}
    for(auto &path:imports)importModel(project,path);
    if(sparks)project.effects.emplace_back();
    auto data=assemble(project);
    if (!script.empty())
        project.script = readText(script);
    if(!build.empty()) {
        Runtime check;
        if(!check.compileProject(project))throw std::runtime_error(check.messages.back());
        if(!plugin.empty())check.load(plugin);
        bundle(project,exe,build,windows,plugin.empty()?nullptr:&check);
        if(save.empty() && ui.empty() && out.empty())return 0;
    }
    if (!save.empty()) {
        fs::create_directories(save.parent_path());
        project.save(save);
        file=save;
        if (ui.empty() && out.empty())
            return 0;
    }
    Runtime runtime;
    if (!runtime.compileProject(project))
        throw std::runtime_error(runtime.messages.back());
    if (!plugin.empty())
        runtime.load(plugin);
    Display display;
    display.start(w, h, !out.empty() || !ui.empty());
    auto renderer = createOpenGL(data, settings);
    if (from == -1)
        from = out.empty() ? std::min(project.duration * .67f, 8.f) : 0.f;
    if (!out.empty()) {
        Export job;
        job.begin(project, runtime, out, w, h, fps ? fps : project.fps, from, to < 0 ? project.duration : to,
                  speed);
        while (job.running) {
            job.step(project, runtime, *renderer,data);
            std::cout << job.number << "/" << job.total << std::endl;
        }
        return 0;
    }
    if (display.win) {
        glfwSetWindowTitle(display.win, "Gaze Studio  /  0.7");
        glfwSetWindowSizeLimits(display.win, 1100, 700, GLFW_DONT_CARE, GLFW_DONT_CARE);
    }
    return edit(display.win, renderer, data,settings, project, runtime, ui, file, w, h, exe, page, from);
} catch (const std::exception &e) {
    std::cerr << "Gaze: " << e.what() << '\n';
    return 1;
}

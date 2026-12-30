#include "Display.hpp"
#include "Scene.hpp"

int main(int argc, char **argv) try {
    fs::path map, project, capture;
    std::vector<fs::path> plugins;
    Settings settings{true, true};
    for (int i = 1; i < argc; ++i) {
        std::string flag = argv[i];
        if (++i == argc)
            throw std::runtime_error("Missing value for " + flag);
        if (flag == "--quality")
            settings.quality = qualityIndex(argv[i]);
        else if(flag=="--plugin")plugins.push_back(fs::absolute(argv[i]));
        else if (flag == "--map")
            map = fs::absolute(argv[i]);
        else if (flag == "--project")
            project = fs::absolute(argv[i]);
        else if (flag == "--capture")
            capture = fs::absolute(argv[i]);
        else
            throw std::runtime_error("Unknown option " + flag);
    }
    auto exe=fs::absolute(argv[0]).parent_path();
    if(project.empty() && map.empty() && fs::exists(exe/"game.gaze")) {
        project=exe/"game.gaze";
        fs::current_path(exe);
    } else if(!fs::exists("assets/sky.hdr"))fs::current_path(exe);
    auto scene=project.empty()?gaze::Project::demo(Map(map.empty()?fs::path("assets/Solis.glb"):map)):gaze::Project::read(project);
    if(!map.empty()){scene.baseMap=map.string();scene.blank=false;}
    auto data=gaze::assemble(scene);
    gaze::Runtime runtime;
    if (!runtime.compile(scene.script))
        throw std::runtime_error(runtime.messages.back());
    for(auto &file:plugins)runtime.load(file);
    Display display;
    int w = 1280, h = 720;
    display.start(w, h, !capture.empty());
    auto renderer = createOpenGL(data, settings);
    auto window = display.win;
    runtime.key=[window](int key){return window && key>=32 && key<=GLFW_KEY_LAST && glfwGetKey(window,key)==GLFW_PRESS;};
    if (window)
        glfwSetWindowTitle(window, "Gaze Engine");
    double start = window ? glfwGetTime() : 0;
    do {
        if (window) {
            glfwPollEvents();
            glfwGetFramebufferSize(window, &w, &h);
            if (w < 1 || h < 1) {
                glfwWaitEvents();
                continue;
            }
            if (glfwGetKey(window, GLFW_KEY_ESCAPE))
                break;
        }
        float t = capture.empty() ? float(glfwGetTime() - start) : 0.f;
        if (t >= scene.duration) {
            runtime.reset();
            start = glfwGetTime();
            t = 0;
        }
        auto frame = runtime.evaluate(scene, t);
        if (!runtime.healthy())
            throw std::runtime_error(runtime.messages.back());
        renderer->materials(frame.materials);
        gaze::playClips(*renderer,data,frame,t);
        renderer->sync(gaze::instances(frame,t));
        runtime.renderHooks(*renderer,data,nullptr);
        auto stats=renderer->draw(frame.camera, w, h, t);
        runtime.renderHooks(*renderer,data,&stats);
        if (!capture.empty()) {
            renderer->save(capture);
            break;
        }
        renderer->present();
        glfwSwapBuffers(window);
    } while (!glfwWindowShouldClose(window));
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}

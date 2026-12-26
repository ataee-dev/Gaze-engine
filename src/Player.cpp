#include "Display.hpp"
#include "Runtime.hpp"

int main(int argc, char **argv) try {
    fs::path map, project, capture;
    Settings settings{true, true};
    for (int i = 1; i < argc; ++i) {
        std::string flag = argv[i];
        if (++i == argc)
            throw std::runtime_error("Missing value for " + flag);
        if (flag == "--quality")
            settings.quality = qualityIndex(argv[i]);
        else if (flag == "--map")
            map = fs::absolute(argv[i]);
        else if (flag == "--project")
            project = fs::absolute(argv[i]);
        else if (flag == "--capture")
            capture = fs::absolute(argv[i]);
        else
            throw std::runtime_error("Unknown option " + flag);
    }
    if (!fs::exists("assets/Solis.glb"))
        fs::current_path(fs::absolute(argv[0]).parent_path());
    Map data(map.empty() ? fs::path("assets/Solis.glb") : map);
    auto scene = project.empty() ? gaze::Project::demo(data) : gaze::Project::read(project);
    gaze::Runtime runtime;
    if (!runtime.compile(scene.script))
        throw std::runtime_error(runtime.messages.back());
    Display display;
    int w = 1280, h = 720;
    display.start(w, h, !capture.empty());
    auto renderer = createOpenGL(data, settings);
    auto window = display.win;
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
        renderer->sync(gaze::placements(frame.actors));
        renderer->draw(frame.camera, w, h, t);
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

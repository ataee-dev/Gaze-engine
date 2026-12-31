#include "Display.hpp"
#include "Scene.hpp"
#include "Controls.hpp"
#include "World06.hpp"

int main(int argc, char **argv) try {
    fs::path map, project, capture, input;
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
        else if (flag == "--replay")input=fs::absolute(argv[i]);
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
    if(!input.empty()){
        if(capture.empty())throw std::invalid_argument("Replay requires --capture");
        gaze::replay(scene,input,capture,true);
        return 0;
    }
    auto data=gaze::assemble(scene);
    gaze::Runtime runtime;
    if (!runtime.compileProject(scene,true))
        throw std::runtime_error(runtime.messages.back());
    for(auto &file:plugins)runtime.load(file);
    Display display;
    int w = 1280, h = 720;
    display.start(w, h, !capture.empty());
    auto renderer = createOpenGL(data, settings);
    auto window = display.win;
    gaze::AudioOutput audio;
    runtime.input=[window](int key){return gaze::control(window,key);};
    runtime.key=[window](int key){return window && key>=32 && key<=GLFW_KEY_LAST && glfwGetKey(window,key)==GLFW_PRESS;};
    if (window)
        glfwSetWindowTitle(window, scene.title.c_str());
    double start = window ? glfwGetTime() : 0;
    gaze::game::FixedClock clock;
    const bool game=gaze::game::Json::parse(scene.gameData).value("fixedStep",false);
    double previous=start;
    gaze::Frame frame;
    if(game)frame=runtime.evaluate(scene,0);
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
        if (!game && t >= scene.duration) {
            runtime.reset();
            start = glfwGetTime();
            t = 0;
        }
        if(game){
            double now=window?glfwGetTime():0;
            clock.paused=window && !glfwGetWindowAttrib(window,GLFW_FOCUSED);
            if(clock.paused && frame.usesLayers)audio.play(gaze::Frame{});
            clock.advance(now-previous,[&](double seconds){frame=runtime.evaluate(scene,float(seconds)); if(window)audio.play(frame);});
            previous=now;
            t=float(clock.seconds());
        } else frame = runtime.evaluate(scene, t);
        if (!runtime.healthy())
            throw std::runtime_error(runtime.messages.back());
        if(settings.quality>=0)frame.camera.graphics.quality=settings.quality;
        renderer->materials(frame.materials);
        gaze::playClips(*renderer,data,frame,t);
        renderer->sync(gaze::instances(frame,t));
        runtime.renderHooks(*renderer,data,nullptr);
        auto stats=renderer->draw(frame.camera, w, h, t);
        runtime.renderHooks(*renderer,data,&stats);
        gaze::drawCanvas(*renderer,frame,w,h);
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
